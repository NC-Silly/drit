#pragma once

#include "ast.h"
#include "common.h"

#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace drit {

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);

    std::vector<StmtPtr> parse();

private:
    std::vector<Token> tokens_;
    size_t pos_ = 0;

    const Token& peek(int offset = 0) const;
    Token advance();
    bool check(TokenType type) const;
    bool match(TokenType type);
    Token expect(TokenType type, const std::string& message);
    [[noreturn]] void error(const Token& token, const std::string& message) const;

    std::vector<StmtPtr> parseBlock(const std::unordered_set<TokenType>& stops);
    StmtPtr makeStatement(StmtKind kind);
    StmtPtr parseStatement();
    StmtPtr parseDeclaration();
    StmtPtr parseFunction();
    StmtPtr parseIf();
    StmtPtr parseWhile();
    StmtPtr parseFor();
    StmtPtr parseReturn();

    ExprPtr makeLiteralNumber(double value);
    ExprPtr makeLiteralString(const std::string& value);
    ExprPtr makeLiteralBool(bool value);
    ExprPtr makeLiteralNil();
    ExprPtr makeLiteralWildcard();

    ExprPtr parseExpression(int minPrecedence = 1);
    ExprPtr parseUnary();
    ExprPtr parsePower();
    ExprPtr parsePrimary();
    ExprPtr parseAtom();
};

}