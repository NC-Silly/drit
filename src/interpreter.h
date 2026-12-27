#pragma once

#include "ast.h"
#include "value.h"

#include <memory>
#include <random>
#include <string>
#include <vector>

namespace drit {

struct Interpreter {
    std::shared_ptr<Env> globals;
    std::mt19937_64 randomNumberGenerator;

    Interpreter();
    void registerBuiltins();

    Value call(const Value& functionValue, const std::vector<Value>& arguments);
    Value evaluate(const ExprPtr& expression, const std::shared_ptr<Env>& environment);
    ExecutionResult executeBlock(const std::vector<StmtPtr>& statements,
                                const std::shared_ptr<Env>& environment);
    ExecutionResult executeStatement(const Stmt& statement,
                                    const std::shared_ptr<Env>& environment);
    void assign(const std::string& name, const Value& value, const std::shared_ptr<Env>& environment);
    Value coerceValue(Value value, const std::string& typeName);

    static bool isTruthy(const Value& value);
    static bool valuesEqual(const Value& left, const Value& right);
    static double toNumber(const Value& value);
    static std::string formatNumber(double value);
    static std::string toStringValue(const Value& value);
    static Value applyBinary(BinaryOp op, const Value& left, const Value& right);
    static int compareValues(const Value& left, const Value& right);
    static double numberArgument(const std::vector<Value>& arguments, size_t index, double fallback);
    static std::string stringArgument(const std::vector<Value>& arguments, size_t index, const std::string& fallback);
    static long long randomInteger(long long minimum, long long maximum);

    Value mathRandom(const std::vector<Value>& arguments);
};

}