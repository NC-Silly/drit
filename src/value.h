#pragma once

#include "ast.h"

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace drit {

struct Env;
struct Function;
struct Interpreter;

enum class ValueType {
    Nil,
    Boolean,
    Number,
    String,
    Function,
    Wildcard
};

struct Value {
    ValueType type = ValueType::Nil;
    bool boolean = false;
    double number = 0;
    std::string text;
    std::shared_ptr<Function> function;

    static Value nil() {
        Value value;
        value.type = ValueType::Nil;
        return value;
    }

    static Value booleanValue(bool value) {
        Value result;
        result.type = ValueType::Boolean;
        result.boolean = value;
        return result;
    }

    static Value numberValue(double value) {
        Value result;
        result.type = ValueType::Number;
        result.number = value;
        return result;
    }

    static Value stringValue(const std::string& value) {
        Value result;
        result.type = ValueType::String;
        result.text = value;
        return result;
    }

    static Value functionValue(const std::shared_ptr<Function>& value) {
        Value result;
        result.type = ValueType::Function;
        result.function = value;
        return result;
    }

    static Value wildcardValue() {
        Value result;
        result.type = ValueType::Wildcard;
        return result;
    }
};

struct Function {
    bool native = false;
    std::function<Value(const std::vector<Value>&)> nativeFunction;
    std::vector<std::string> params;
    std::vector<StmtPtr> body;
    std::shared_ptr<Env> closure;
};

struct Env {
    std::unordered_map<std::string, Value> values;
    std::shared_ptr<Env> parent;

    void define(const std::string& name, const Value& value) {
        values[name] = value;
    }

    Value lookup(const std::string& name) const {
        for (const Env* current = this; current != nullptr; current = current->parent.get()) {
            auto it = current->values.find(name);
            if (it != current->values.end()) return it->second;
        }
        if (name.find('.') == std::string::npos) return Value::stringValue(name);
        return Value::nil();
    }
};

struct ExecutionResult {
    bool returned = false;
    Value value = Value::nil();
};

}