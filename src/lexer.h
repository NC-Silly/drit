#pragma once

#include "common.h"

#include <string>
#include <vector>

namespace drit {

class Lexer {
public:
    explicit Lexer(std::string source);

    std::vector<Token> tokenize();

private:
    std::string source_;
    size_t pos_ = 0;
    int line_ = 1;
    int column_ = 1;

    char peek(int offset = 0) const;
    void advance();
    void skipLineComment();
    Token makeToken(TokenType type, int line, int column) const;
    Token nextToken();
};

}