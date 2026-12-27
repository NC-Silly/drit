#pragma once

#include <memory>
#include <string>
#include <vector>

namespace drit {

enum class ExprKind {
    Literal,
    Variable,
    Binary,
    Unary,
    Call
};

enum class BinaryOp {
    Add,
    Sub,
    Mul,
    Div,
    Mod,
    Pow,
    Concat,
    Equal,
    NotEqual,
    Less,
    Greater,
    LessEqual,
    GreaterEqual,
    LogicalAnd,
    LogicalOr
};

enum class UnaryOp {
    Negate,
    Not,
    Length
};

struct Expr;
using ExprPtr = std::shared_ptr<Expr>;

struct Expr {
    ExprKind kind = ExprKind::Literal;
    double number = 0;
    bool boolean = false;
    bool isNil = false;
    bool wildcard = false;
    bool isString = false;
    bool hasBoolean = false;
    std::string text;
    BinaryOp op = BinaryOp::Add;
    UnaryOp unary = UnaryOp::Negate;
    ExprPtr left;
    ExprPtr right;
    ExprPtr operand;
    std::vector<ExprPtr> args;
};

enum class StmtKind {
    Declare,
    Assign,
    Function,
    If,
    While,
    For,
    Return,
    Expression
};

struct Stmt;
using StmtPtr = std::shared_ptr<Stmt>;

struct IfBranch {
    ExprPtr condition;
    std::vector<StmtPtr> body;
};

struct Stmt {
    StmtKind kind = StmtKind::Expression;
    std::string name;
    std::string typeName;
    ExprPtr value;
    ExprPtr condition;
    std::vector<StmtPtr> body;
    std::vector<IfBranch> branches;
    std::vector<StmtPtr> elseBody;
    std::vector<std::string> params;
    std::string loopName;
    ExprPtr start;
    ExprPtr stop;
    ExprPtr step;
    int line = 1;
};

}
