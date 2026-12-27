#include "interpreter.h"

#include "common.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace drit {

Interpreter::Interpreter()
    : globals(std::make_shared<Env>()), randomNumberGenerator(std::random_device{}()) {
    registerBuiltins();
}

Value Interpreter::call(const Value& functionValue, const std::vector<Value>& arguments) {
    if (functionValue.type != ValueType::Function) {
        throw RuntimeError("attempt to call a non-function value");
    }
    const Function& function = *functionValue.function;
    if (function.native) return function.nativeFunction(arguments);

    auto callEnvironment = std::make_shared<Env>();
    callEnvironment->parent = function.closure;
    for (size_t i = 0; i < function.params.size(); ++i) {
        callEnvironment->define(function.params[i],
                               i < arguments.size() ? arguments[i] : Value::nil());
    }
    ExecutionResult result = executeBlock(function.body, callEnvironment);
    return result.returned ? result.value : Value::nil();
}

Value Interpreter::evaluate(const ExprPtr& expression, const std::shared_ptr<Env>& environment) {
    if (!expression) return Value::nil();

    switch (expression->kind) {
        case ExprKind::Literal:
            if (expression->wildcard) return Value::wildcardValue();
            if (expression->isNil) return Value::nil();
            if (expression->isString) return Value::stringValue(expression->text);
            if (expression->hasBoolean) return Value::booleanValue(expression->boolean);
            return Value::numberValue(expression->number);

        case ExprKind::Variable:
            return environment->lookup(expression->text);

        case ExprKind::Unary: {
            Value value = evaluate(expression->operand, environment);
            switch (expression->unary) {
                case UnaryOp::Negate:
                    return Value::numberValue(-toNumber(value));
                case UnaryOp::Not:
                    return Value::booleanValue(!isTruthy(value));
                case UnaryOp::Length:
                    return Value::numberValue(static_cast<double>(toStringValue(value).size()));
            }
            break;
        }

        case ExprKind::Binary: {
            if (expression->op == BinaryOp::LogicalAnd) {
                Value left = evaluate(expression->left, environment);
                if (!isTruthy(left)) return left;
                return evaluate(expression->right, environment);
            }
            if (expression->op == BinaryOp::LogicalOr) {
                Value left = evaluate(expression->left, environment);
                if (isTruthy(left)) return left;
                return evaluate(expression->right, environment);
            }
            return applyBinary(expression->op, evaluate(expression->left, environment),
                              evaluate(expression->right, environment));
        }

        case ExprKind::Call: {
            Value functionValue = evaluate(expression->left, environment);
            std::vector<Value> arguments;
            arguments.reserve(expression->args.size());
            for (const auto& argument : expression->args) {
                arguments.push_back(evaluate(argument, environment));
            }
            return call(functionValue, arguments);
        }
    }
    return Value::nil();
}

ExecutionResult Interpreter::executeBlock(const std::vector<StmtPtr>& statements,
                                        const std::shared_ptr<Env>& environment) {
    ExecutionResult result;
    for (const auto& statement : statements) {
        ExecutionResult statementResult = executeStatement(*statement, environment);
        if (statementResult.returned) return statementResult;
    }
    return result;
}

ExecutionResult Interpreter::executeStatement(const Stmt& statement,
                                            const std::shared_ptr<Env>& environment) {
    switch (statement.kind) {
        case StmtKind::Declare: {
            Value value = statement.value ? evaluate(statement.value, environment) : Value::nil();
            if (!statement.typeName.empty()) value = coerceValue(value, statement.typeName);
            environment->define(statement.name, value);
            return {};
        }
        case StmtKind::Assign: {
            Value value = statement.value ? evaluate(statement.value, environment) : Value::nil();
            assign(statement.name, value, environment);
            return {};
        }
        case StmtKind::Function: {
            auto function = std::make_shared<Function>();
            function->params = statement.params;
            function->body = statement.body;
            function->closure = environment;
            environment->define(statement.name, Value::functionValue(function));
            return {};
        }
        case StmtKind::If: {
            for (const auto& branch : statement.branches) {
                if (isTruthy(evaluate(branch.condition, environment))) {
                    return executeBlock(branch.body, environment);
                }
            }
            if (!statement.elseBody.empty()) return executeBlock(statement.elseBody, environment);
            return {};
        }
        case StmtKind::While: {
            while (isTruthy(evaluate(statement.condition, environment))) {
                ExecutionResult result = executeBlock(statement.body, environment);
                if (result.returned) return result;
            }
            return {};
        }
        case StmtKind::For: {
            double start = toNumber(evaluate(statement.start, environment));
            double stop = toNumber(evaluate(statement.stop, environment));
            double step = statement.step ? toNumber(evaluate(statement.step, environment)) : 1.0;
            if (step == 0.0) throw RuntimeError("for loop step cannot be zero");
            for (double current = start; step > 0 ? current <= stop : current >= stop; current += step) {
                auto iterationEnvironment = std::make_shared<Env>();
                iterationEnvironment->parent = environment;
                iterationEnvironment->define(statement.loopName, Value::numberValue(current));
                ExecutionResult result = executeBlock(statement.body, iterationEnvironment);
                if (result.returned) return result;
            }
            return {};
        }
        case StmtKind::Return: {
            ExecutionResult result;
            result.returned = true;
            result.value = statement.value ? evaluate(statement.value, environment) : Value::nil();
            return result;
        }
        case StmtKind::Expression:
            evaluate(statement.value, environment);
            return {};
    }
    return {};
}

void Interpreter::assign(const std::string& name, const Value& value, const std::shared_ptr<Env>& environment) {
    for (Env* current = environment.get(); current != nullptr; current = current->parent.get()) {
        auto it = current->values.find(name);
        if (it != current->values.end()) {
            it->second = value;
            return;
        }
    }
    globals->values[name] = value;
}

Value Interpreter::coerceValue(Value value, const std::string& typeName) {
    if (typeName == "string") return Value::stringValue(toStringValue(value));
    if (typeName == "bool" || typeName == "boolean") {
        if (value.type == ValueType::Boolean) return value;
        if (value.type == ValueType::Number) return Value::booleanValue(value.number != 0);
        if (value.type == ValueType::String) {
            std::string lowered = value.text;
            std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            if (lowered == "true") return Value::booleanValue(true);
            if (lowered == "false") return Value::booleanValue(false);
        }
        return Value::booleanValue(isTruthy(value));
    }
    if (typeName == "number" || typeName == "integer") return Value::numberValue(toNumber(value));
    return value;
}

bool Interpreter::isTruthy(const Value& value) {
    if (value.type == ValueType::Boolean) return value.boolean;
    if (value.type == ValueType::Nil) return false;
    return true;
}

bool Interpreter::valuesEqual(const Value& left, const Value& right) {
    if (left.type != right.type) {
        if (left.type == ValueType::Number && right.type == ValueType::Number) return left.number == right.number;
        return false;
    }
    switch (left.type) {
        case ValueType::Nil: return true;
        case ValueType::Boolean: return left.boolean == right.boolean;
        case ValueType::Number: return left.number == right.number;
        case ValueType::String: return left.text == right.text;
        case ValueType::Function: return left.function == right.function;
        case ValueType::Wildcard: return false;
    }
    return false;
}

double Interpreter::toNumber(const Value& value) {
    switch (value.type) {
        case ValueType::Number: return value.number;
        case ValueType::String: {
            std::string text = value.text;
            char* end = nullptr;
            double result = std::strtod(text.c_str(), &end);
            if (end == text.c_str() || *end != '\0') throw RuntimeError("expected a number but got '" + text + "'");
            return result;
        }
        default: throw RuntimeError("expected a number");
    }
}

std::string Interpreter::formatNumber(double value) {
    if (std::isinf(value)) return value > 0 ? "inf" : "-inf";
    if (std::isnan(value)) return "nan";
    if (value == std::floor(value) && std::fabs(value) < 1e15) {
        std::ostringstream out;
        out << static_cast<long long>(value);
        return out.str();
    }
    std::ostringstream out;
    out << std::setprecision(15) << value;
    return out.str();
}

std::string Interpreter::toStringValue(const Value& value) {
    switch (value.type) {
        case ValueType::Nil: return "nil";
        case ValueType::Boolean: return value.boolean ? "true" : "false";
        case ValueType::Number: return formatNumber(value.number);
        case ValueType::String: return value.text;
        case ValueType::Function: return "function";
        case ValueType::Wildcard: return "?";
    }
    return "";
}

Value Interpreter::applyBinary(BinaryOp op, const Value& left, const Value& right) {
    switch (op) {
        case BinaryOp::Add: {
            if (left.type == ValueType::Number && right.type == ValueType::Number) {
                return Value::numberValue(left.number + right.number);
            }
            if (left.type == ValueType::String || right.type == ValueType::String) {
                return Value::stringValue(toStringValue(left) + toStringValue(right));
            }
            throw RuntimeError("cannot add these values");
        }
        case BinaryOp::Sub:
            return Value::numberValue(toNumber(left) - toNumber(right));
        case BinaryOp::Mul:
            return Value::numberValue(toNumber(left) * toNumber(right));
        case BinaryOp::Div:
            return Value::numberValue(toNumber(left) / toNumber(right));
        case BinaryOp::Mod:
            return Value::numberValue(std::fmod(toNumber(left), toNumber(right)));
        case BinaryOp::Pow:
            return Value::numberValue(std::pow(toNumber(left), toNumber(right)));
        case BinaryOp::Concat:
            return Value::stringValue(toStringValue(left) + toStringValue(right));
        case BinaryOp::Equal:
            return Value::booleanValue(valuesEqual(left, right));
        case BinaryOp::NotEqual:
            return Value::booleanValue(!valuesEqual(left, right));
        case BinaryOp::Less:
            return Value::booleanValue(compareValues(left, right) < 0);
        case BinaryOp::Greater:
            return Value::booleanValue(compareValues(left, right) > 0);
        case BinaryOp::LessEqual:
            return Value::booleanValue(compareValues(left, right) <= 0);
        case BinaryOp::GreaterEqual:
            return Value::booleanValue(compareValues(left, right) >= 0);
        case BinaryOp::LogicalAnd:
        case BinaryOp::LogicalOr:
            return Value::booleanValue(isTruthy(left) && isTruthy(right));
    }
    return Value::nil();
}

int Interpreter::compareValues(const Value& left, const Value& right) {
    if (left.type == ValueType::Number && right.type == ValueType::Number) {
        if (left.number < right.number) return -1;
        if (left.number > right.number) return 1;
        return 0;
    }
    if (left.type == ValueType::String && right.type == ValueType::String) {
        if (left.text < right.text) return -1;
        if (left.text > right.text) return 1;
        return 0;
    }
    throw RuntimeError("cannot compare these values");
}

double Interpreter::numberArgument(const std::vector<Value>& arguments, size_t index, double fallback) {
    if (index >= arguments.size()) return fallback;
    if (arguments[index].type == ValueType::Wildcard) return fallback;
    return toNumber(arguments[index]);
}

std::string Interpreter::stringArgument(const std::vector<Value>& arguments, size_t index, const std::string& fallback) {
    if (index >= arguments.size()) return fallback;
    return toStringValue(arguments[index]);
}

long long Interpreter::randomInteger(long long minimum, long long maximum) {
    if (maximum <= minimum) return minimum;
    static thread_local std::mt19937_64 fallback(std::random_device{}());
    std::uniform_int_distribution<long long> distribution(minimum, maximum);
    return distribution(fallback);
}

Value Interpreter::mathRandom(const std::vector<Value>& arguments) {
    if (arguments.empty()) {
        std::uniform_real_distribution<double> distribution(0.0, 1.0);
        return Value::numberValue(distribution(randomNumberGenerator));
    }

    if (arguments.size() == 1) {
        if (arguments[0].type == ValueType::Wildcard) return Value::numberValue(randomInteger(1, 100));
        double maximum = toNumber(arguments[0]);
        if (maximum <= 0) return Value::numberValue(0);
        return Value::numberValue(static_cast<double>(randomInteger(1, static_cast<long long>(maximum))));
    }

    long long minimum = arguments[0].type == ValueType::Wildcard ? 1 : static_cast<long long>(toNumber(arguments[0]));
    long long maximum = arguments[1].type == ValueType::Wildcard ? 100 : static_cast<long long>(toNumber(arguments[1]));
    if (minimum > maximum) std::swap(minimum, maximum);
    return Value::numberValue(static_cast<double>(randomInteger(minimum, maximum)));
}

void Interpreter::registerBuiltins() {
    auto add = [this](const std::string& name, std::function<Value(const std::vector<Value>&)> function) {
        auto builtin = std::make_shared<Function>();
        builtin->native = true;
        builtin->nativeFunction = std::move(function);
        globals->define(name, Value::functionValue(builtin));
    };

    add("print", [](const std::vector<Value>& arguments) {
        for (size_t i = 0; i < arguments.size(); ++i) {
            if (i > 0) std::cout << ' ';
            std::cout << toStringValue(arguments[i]);
        }
        std::cout << '\n';
        return Value::nil();
    });

    add("type", [](const std::vector<Value>& arguments) {
        if (arguments.empty()) return Value::stringValue("nil");
        switch (arguments[0].type) {
            case ValueType::Nil: return Value::stringValue("nil");
            case ValueType::Boolean: return Value::stringValue("boolean");
            case ValueType::Number: return Value::stringValue("number");
            case ValueType::String: return Value::stringValue("string");
            case ValueType::Function: return Value::stringValue("function");
            case ValueType::Wildcard: return Value::stringValue("number");
        }
        return Value::stringValue("nil");
    });

    add("tostring", [](const std::vector<Value>& arguments) {
        return Value::stringValue(arguments.empty() ? "nil" : toStringValue(arguments[0]));
    });

    add("tonumber", [](const std::vector<Value>& arguments) {
        if (arguments.empty()) return Value::nil();
        if (arguments[0].type == ValueType::Number) return arguments[0];
        if (arguments[0].type == ValueType::String) {
            try {
                return Value::numberValue(toNumber(arguments[0]));
            } catch (...) {
                return Value::nil();
            }
        }
        return Value::nil();
    });

    globals->define("math.pi", Value::numberValue(kPi));
    globals->define("math.huge", Value::numberValue(std::numeric_limits<double>::infinity()));
    globals->define("math.nan", Value::numberValue(std::numeric_limits<double>::quiet_NaN()));
    add("math.abs", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::fabs(numberArgument(arguments, 0, 0.0)));
    });
    add("math.ceil", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::ceil(numberArgument(arguments, 0, 0.0)));
    });
    add("math.floor", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::floor(numberArgument(arguments, 0, 0.0)));
    });
    add("math.sqrt", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::sqrt(numberArgument(arguments, 0, 0.0)));
    });
    add("math.exp", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::exp(numberArgument(arguments, 0, 0.0)));
    });
    add("math.log", [](const std::vector<Value>& arguments) {
        double value = numberArgument(arguments, 0, 0.0);
        if (arguments.size() < 2) return Value::numberValue(std::log(value));
        double base = toNumber(arguments[1]);
        return Value::numberValue(std::log(value) / std::log(base));
    });
    add("math.sin", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::sin(numberArgument(arguments, 0, 0.0)));
    });
    add("math.cos", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::cos(numberArgument(arguments, 0, 0.0)));
    });
    add("math.tan", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::tan(numberArgument(arguments, 0, 0.0)));
    });
    add("math.asin", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::asin(numberArgument(arguments, 0, 0.0)));
    });
    add("math.acos", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::acos(numberArgument(arguments, 0, 0.0)));
    });
    add("math.atan", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::atan(numberArgument(arguments, 0, 0.0)));
    });
    add("math.atan2", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::atan2(numberArgument(arguments, 0, 0.0),
                                            numberArgument(arguments, 1, 0.0)));
    });
    add("math.sinh", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::sinh(numberArgument(arguments, 0, 0.0)));
    });
    add("math.cosh", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::cosh(numberArgument(arguments, 0, 0.0)));
    });
    add("math.tanh", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::tanh(numberArgument(arguments, 0, 0.0)));
    });
    add("math.deg", [](const std::vector<Value>& arguments) {
        return Value::numberValue(numberArgument(arguments, 0, 0.0) * 180.0 / kPi);
    });
    add("math.rad", [](const std::vector<Value>& arguments) {
        return Value::numberValue(numberArgument(arguments, 0, 0.0) * kPi / 180.0);
    });
    add("math.fmod", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::fmod(numberArgument(arguments, 0, 0.0),
                                           numberArgument(arguments, 1, 0.0)));
    });
    add("math.pow", [](const std::vector<Value>& arguments) {
        return Value::numberValue(std::pow(numberArgument(arguments, 0, 0.0),
                                          numberArgument(arguments, 1, 0.0)));
    });
    add("math.max", [](const std::vector<Value>& arguments) {
        if (arguments.empty()) return Value::numberValue(0);
        double result = toNumber(arguments[0]);
        for (size_t i = 1; i < arguments.size(); ++i) result = std::max(result, toNumber(arguments[i]));
        return Value::numberValue(result);
    });
    add("math.min", [](const std::vector<Value>& arguments) {
        if (arguments.empty()) return Value::numberValue(0);
        double result = toNumber(arguments[0]);
        for (size_t i = 1; i < arguments.size(); ++i) result = std::min(result, toNumber(arguments[i]));
        return Value::numberValue(result);
    });
    add("math.random", [this](const std::vector<Value>& arguments) { return mathRandom(arguments); });
    add("math.randomseed", [this](const std::vector<Value>& arguments) {
        if (arguments.empty()) randomNumberGenerator = std::mt19937_64(std::random_device{}());
        else randomNumberGenerator.seed(static_cast<std::uint64_t>(static_cast<long long>(toNumber(arguments[0]))));
        return Value::nil();
    });

    add("string.len", [](const std::vector<Value>& arguments) {
        return Value::numberValue(static_cast<double>(stringArgument(arguments, 0, "").size()));
    });
    add("string.upper", [](const std::vector<Value>& arguments) {
        std::string value = stringArgument(arguments, 0, "");
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });
        return Value::stringValue(value);
    });
    add("string.lower", [](const std::vector<Value>& arguments) {
        std::string value = stringArgument(arguments, 0, "");
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return Value::stringValue(value);
    });
    add("string.sub", [](const std::vector<Value>& arguments) {
        std::string value = stringArgument(arguments, 0, "");
        long long start = arguments.size() > 1 ? static_cast<long long>(toNumber(arguments[1])) : 1;
        long long end = arguments.size() > 2 ? static_cast<long long>(toNumber(arguments[2])) : static_cast<long long>(value.size());
        if (start < 0) start = static_cast<long long>(value.size()) + start + 1;
        if (end < 0) end = static_cast<long long>(value.size()) + end + 1;
        start = std::max<long long>(start, 1);
        end = std::min<long long>(end, static_cast<long long>(value.size()));
        if (start > end || start > static_cast<long long>(value.size())) return Value::stringValue("");
        return Value::stringValue(value.substr(static_cast<size_t>(start - 1),
                                              static_cast<size_t>(end - start + 1)));
    });
}

}