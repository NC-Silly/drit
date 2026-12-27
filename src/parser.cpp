#include "parser.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace drit {

Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

std::vector<StmtPtr> Parser::parse() {
    auto statements = parseBlock({});
    expect(TokenType::End, "unexpected end of input");
    return statements;
}

const Token& Parser::peek(int offset) const {
    size_t index = pos_ + offset;
    if (index >= tokens_.size()) return tokens_.back();
    return tokens_[index];
}

Token Parser::advance() {
    Token token = tokens_[pos_];
    if (pos_ < tokens_.size() - 1) ++pos_;
    return token;
}

bool Parser::check(TokenType type) const {
    return peek().type == type;
}

bool Parser::match(TokenType type) {
    if (!check(type)) return false;
    advance();
    return true;
}

Token Parser::expect(TokenType type, const std::string& message) {
    if (!check(type)) {
        Token token = peek();
        throw ParseError(message + " at line " + std::to_string(token.line) +
                         " column " + std::to_string(token.column) +
                         " but found '" + token.text + "'");
    }
    return advance();
}

[[noreturn]] void Parser::error(const Token& token, const std::string& message) const {
    throw ParseError(message + " at line " + std::to_string(token.line) +
                     " column " + std::to_string(token.column));
}

std::vector<StmtPtr> Parser::parseBlock(const std::unordered_set<TokenType>& stops) {
    std::vector<StmtPtr> statements;
    while (true) {
        TokenType type = peek().type;
        if (type == TokenType::End || stops.count(type)) break;
        if (type == TokenType::Semicolon) {
            advance();
            continue;
        }
        statements.push_back(parseStatement());
    }
    return statements;
}

StmtPtr Parser::makeStatement(StmtKind kind) {
    auto statement = std::make_shared<Stmt>();
    statement->kind = kind;
    statement->line = peek().line;
    return statement;
}

StmtPtr Parser::parseStatement() {
    if (check(NewKw)) {
        advance();
        return parseDeclaration();
    }
    if (check(FunctionKw)) {
        advance();
        return parseFunction();
    }
    if (check(IfKw)) {
        advance();
        return parseIf();
    }
    if (check(WhileKw)) {
        advance();
        return parseWhile();
    }
    if (check(ForKw)) {
        advance();
        return parseFor();
    }
    if (check(ReturnKw)) {
        advance();
        return parseReturn();
    }
    if (check(Identifier) && peek(1).type == TokenType::Assign) {
        auto statement = makeStatement(StmtKind::Assign);
        statement->name = advance().text;
        advance();
        statement->value = parseExpression();
        return statement;
    }

    auto statement = makeStatement(StmtKind::Expression);
    statement->value = parseExpression();
    return statement;
}

StmtPtr Parser::parseDeclaration() {
    Token first = advance();
    if (first.type != TokenType::Identifier) {
        error(first, "expected a variable name after new");
    }
    if (peek().type == TokenType::Assign) {
        auto statement = makeStatement(StmtKind::Declare);
        statement->name = first.text;
        advance();
        statement->value = parseExpression();
        return statement;
    }
    if (peek().type == TokenType::Identifier && peek(1).type == TokenType::Assign) {
        auto statement = makeStatement(StmtKind::Declare);
        statement->typeName = first.text;
        statement->name = advance().text;
        advance();
        statement->value = parseExpression();
        return statement;
    }
    auto statement = makeStatement(StmtKind::Declare);
    statement->name = first.text;
    return statement;
}

StmtPtr Parser::parseFunction() {
    bool extraParen = match(TokenType::LParen);
    (void)extraParen;
    Token name = expect(TokenType::Identifier, "expected a function name");
    expect(TokenType::LParen, "expected '(' after function name");

    std::vector<std::string> params;
    while (!check(TokenType::RParen)) {
        params.push_back(expect(TokenType::Identifier, "expected a parameter name").text);
        if (!match(TokenType::Comma)) break;
    }
    expect(TokenType::RParen, "expected ')' after parameters");

    auto statement = makeStatement(StmtKind::Function);
    statement->name = name.text;
    statement->params = params;
    statement->body = parseBlock({TokenType::EndKw});
    expect(TokenType::EndKw, "expected 'end' after function body");
    if (extraParen && check(TokenType::RParen)) advance();
    return statement;
}

StmtPtr Parser::parseIf() {
    auto statement = makeStatement(StmtKind::If);
    do {
        IfBranch branch;
        branch.condition = parseExpression();
        match(ThenKw);
        branch.body = parseBlock({TokenType::ElseifKw, TokenType::ElseKw, TokenType::EndKw});
        statement->branches.push_back(std::move(branch));
    } while (match(ElseifKw));

    if (match(ElseKw)) {
        statement->elseBody = parseBlock({TokenType::EndKw});
    }
    expect(TokenType::EndKw, "expected 'end' after if statement");
    return statement;
}

StmtPtr Parser::parseWhile() {
    auto statement = makeStatement(StmtKind::While);
    statement->condition = parseExpression();
    match(DoKw);
    statement->body = parseBlock({TokenType::EndKw});
    expect(TokenType::EndKw, "expected 'end' after while loop");
    return statement;
}

StmtPtr Parser::parseFor() {
    auto statement = makeStatement(StmtKind::For);
    statement->loopName = expect(TokenType::Identifier, "expected a loop variable").text;
    expect(TokenType::Assign, "expected '=' in for loop");
    statement->start = parseExpression();
    expect(TokenType::Comma, "expected ',' in for loop");
    statement->stop = parseExpression();
    if (match(Comma)) statement->step = parseExpression();
    match(DoKw);
    statement->body = parseBlock({TokenType::EndKw});
    expect(TokenType::EndKw, "expected 'end' after for loop");
    return statement;
}

StmtPtr Parser::parseReturn() {
    auto statement = makeStatement(StmtKind::Return);
    if (check(EndKw) || check(ElseifKw) || check(ElseKw)) {
        statement->value = nullptr;
    } else {
        statement->value = parseExpression();
    }
    return statement;
}

ExprPtr Parser::makeLiteralNumber(double value) {
    auto expression = std::make_shared<Expr>();
    expression->kind = ExprKind::Literal;
    expression->number = value;
    return expression;
}

ExprPtr Parser::makeLiteralString(const std::string& value) {
    auto expression = std::make_shared<Expr>();
    expression->kind = ExprKind::Literal;
    expression->isString = true;
    expression->text = value;
    return expression;
}

ExprPtr Parser::makeLiteralBool(bool value) {
    auto expression = std::make_shared<Expr>();
    expression->kind = ExprKind::Literal;
    expression->hasBoolean = true;
    expression->boolean = value;
    return expression;
}

ExprPtr Parser::makeLiteralNil() {
    auto expression = std::make_shared<Expr>();
    expression->kind = ExprKind::Literal;
    expression->isNil = true;
    return expression;
}

ExprPtr Parser::makeLiteralWildcard() {
    auto expression = std::make_shared<Expr>();
    expression->kind = ExprKind::Literal;
    expression->wildcard = true;
    return expression;
}

ExprPtr Parser::parseExpression(int minPrecedence) {
    ExprPtr left = parseUnary();
    while (true) {
        BinaryOp op = BinaryOp::Add;
        int precedence = 1;
        if (check(AndKw)) {
            op = BinaryOp::LogicalAnd;
            precedence = 1;
        } else if (check(OrKw)) {
            op = BinaryOp::LogicalOr;
            precedence = 1;
        } else if (check(EqEq)) {
            op = BinaryOp::Equal;
            precedence = 3;
        } else if (check(Ne)) {
            op = BinaryOp::NotEqual;
            precedence = 3;
        } else if (check(Lt)) {
            op = BinaryOp::Less;
            precedence = 3;
        } else if (check(Gt)) {
            op = BinaryOp::Greater;
            precedence = 3;
        } else if (check(Le)) {
            op = BinaryOp::LessEqual;
            precedence = 3;
        } else if (check(Ge)) {
            op = BinaryOp::GreaterEqual;
            precedence = 3;
        } else if (check(Concat)) {
            op = BinaryOp::Concat;
            precedence = 4;
        } else if (check(Plus)) {
            op = BinaryOp::Add;
            precedence = 5;
        } else if (check(Minus)) {
            op = BinaryOp::Sub;
            precedence = 5;
        } else if (check(Star)) {
            op = BinaryOp::Mul;
            precedence = 6;
        } else if (check(Slash)) {
            op = BinaryOp::Div;
            precedence = 6;
        } else if (check(Percent)) {
            op = BinaryOp::Mod;
            precedence = 6;
        } else if (check(Caret)) {
            op = BinaryOp::Pow;
            precedence = 7;
        } else {
            break;
        }

        if (precedence < minPrecedence) break;
        advance();
        int nextMin = (op == BinaryOp::Pow || op == BinaryOp::Concat) ? precedence : precedence + 1;
        ExprPtr right = parseExpression(nextMin);
        auto expression = std::make_shared<Expr>();
        expression->kind = ExprKind::Binary;
        expression->op = op;
        expression->left = left;
        expression->right = right;
        left = expression;
    }
    return left;
}

ExprPtr Parser::parseUnary() {
    if (check(NotKw)) {
        advance();
        auto expression = std::make_shared<Expr>();
        expression->kind = ExprKind::Unary;
        expression->unary = UnaryOp::Not;
        expression->operand = parseUnary();
        return expression;
    }
    if (check(Minus)) {
        advance();
        auto expression = std::make_shared<Expr>();
        expression->kind = ExprKind::Unary;
        expression->unary = UnaryOp::Negate;
        expression->operand = parseUnary();
        return expression;
    }
    return parsePower();
}

ExprPtr Parser::parsePower() {
    ExprPtr left = parsePrimary();
    if (check(Caret)) {
        advance();
        ExprPtr right = parsePower();
        auto expression = std::make_shared<Expr>();
        expression->kind = ExprKind::Binary;
        expression->op = BinaryOp::Pow;
        expression->left = left;
        expression->right = right;
        return expression;
    }
    return left;
}

ExprPtr Parser::parsePrimary() {
    ExprPtr expression = parseAtom();
    while (check(TokenType::LParen)) {
        advance();
        std::vector<ExprPtr> arguments;
        if (!check(TokenType::RParen)) {
            while (true) {
                arguments.push_back(parseExpression());
                if (!match(TokenType::Comma)) break;
            }
        }
        expect(TokenType::RParen, "expected ')' after arguments");
        auto call = std::make_shared<Expr>();
        call->kind = ExprKind::Call;
        call->left = expression;
        call->args = arguments;
        expression = call;
    }
    return expression;
}

ExprPtr Parser::parseAtom() {
    Token token = peek();
    switch (token.type) {
        case TokenType::Number:
            advance();
            return makeLiteralNumber(token.number);
        case TokenType::String: {
            advance();
            return makeLiteralString(token.stringValue);
        }
        case TokenType::TrueKw:
            advance();
            return makeLiteralBool(true);
        case TokenType::FalseKw:
            advance();
            return makeLiteralBool(false);
        case TokenType::NilKw:
            advance();
            return makeLiteralNil();
        case TokenType::Question:
            advance();
            return makeLiteralWildcard();
        case TokenType::Identifier: {
            advance();
            auto expression = std::make_shared<Expr>();
            expression->kind = ExprKind::Variable;
            expression->text = token.text;
            return expression;
        }
        case TokenType::LParen: {
            advance();
            ExprPtr expression = parseExpression();
            expect(TokenType::RParen, "expected ')'");
            return expression;
        }
        default:
            error(token, "expected an expression");
    }
}

}