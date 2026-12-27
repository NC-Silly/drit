#include "lexer.h"

#include <cctype>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace drit {

Lexer::Lexer(std::string source) : source_(std::move(source)) {}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (pos_ < source_.size()) {
        if (std::isspace(static_cast<unsigned char>(source_[pos_]))) {
            advance();
            continue;
        }
        if (source_[pos_] == '-' && peek(1) == '-') {
            skipLineComment();
            continue;
        }
        tokens.push_back(nextToken());
    }
    Token end;
    end.type = TokenType::End;
    end.line = line_;
    end.column = column_;
    tokens.push_back(end);
    return tokens;
}

char Lexer::peek(int offset) const {
    size_t index = pos_ + static_cast<size_t>(offset);
    return index < source_.size() ? source_[index] : '\0';
}

void Lexer::advance() {
    if (pos_ >= source_.size()) return;
    if (source_[pos_] == '\n') {
        ++line_;
        column_ = 1;
    } else {
        ++column_;
    }
    ++pos_;
}

void Lexer::skipLineComment() {
    while (pos_ < source_.size() && source_[pos_] != '\n') advance();
}

Token Lexer::makeToken(TokenType type, int line, int column) const {
    Token token;
    token.type = type;
    token.line = line;
    token.column = column;
    return token;
}

Token Lexer::nextToken() {
    int line = line_;
    int column = column_;
    char c = source_[pos_];

    if (std::isdigit(static_cast<unsigned char>(c))) {
        size_t start = pos_;
        while (pos_ < source_.size() && std::isdigit(static_cast<unsigned char>(source_[pos_]))) advance();
        if (pos_ < source_.size() && source_[pos_] == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
            advance();
            while (pos_ < source_.size() && std::isdigit(static_cast<unsigned char>(source_[pos_]))) advance();
        }
        if (pos_ < source_.size() && (source_[pos_] == 'e' || source_[pos_] == 'E')) {
            size_t save = pos_;
            advance();
            if (pos_ < source_.size() && (source_[pos_] == '+' || source_[pos_] == '-')) advance();
            if (pos_ < source_.size() && std::isdigit(static_cast<unsigned char>(source_[pos_]))) {
                while (pos_ < source_.size() && std::isdigit(static_cast<unsigned char>(source_[pos_]))) advance();
            } else {
                pos_ = save;
            }
        }
        Token token = makeToken(TokenType::Number, line, column);
        token.text = source_.substr(start, pos_ - start);
        token.number = std::strtod(token.text.c_str(), nullptr);
        return token;
    }

    if (isIdentifierStart(c)) {
        size_t start = pos_;
        while (pos_ < source_.size()) {
            char current = source_[pos_];
            if (std::isalnum(static_cast<unsigned char>(current)) || current == '_') {
                advance();
            } else if (current == '.') {
                if (peek(1) == '.') break;
                advance();
            } else {
                break;
            }
        }
        Token token = makeToken(TokenType::Identifier, line, column);
        token.text = source_.substr(start, pos_ - start);
        if (token.text == "new") token.type = TokenType::NewKw;
        else if (token.text == "function") token.type = TokenType::FunctionKw;
        else if (token.text == "end") token.type = TokenType::EndKw;
        else if (token.text == "if") token.type = TokenType::IfKw;
        else if (token.text == "then") token.type = TokenType::ThenKw;
        else if (token.text == "elseif") token.type = TokenType::ElseifKw;
        else if (token.text == "else") token.type = TokenType::ElseKw;
        else if (token.text == "while") token.type = TokenType::WhileKw;
        else if (token.text == "do") token.type = TokenType::DoKw;
        else if (token.text == "for") token.type = TokenType::ForKw;
        else if (token.text == "return") token.type = TokenType::ReturnKw;
        else if (token.text == "and") token.type = TokenType::AndKw;
        else if (token.text == "or") token.type = TokenType::OrKw;
        else if (token.text == "not") token.type = TokenType::NotKw;
        else if (token.text == "true") token.type = TokenType::TrueKw;
        else if (token.text == "false") token.type = TokenType::FalseKw;
        else if (token.text == "nil") token.type = TokenType::NilKw;
        return token;
    }

    if (c == '"' || c == '\'') {
        char quote = c;
        advance();
        std::string value;
        while (pos_ < source_.size()) {
            char current = source_[pos_];
            if (current == quote) {
                advance();
                Token token = makeToken(TokenType::String, line, column);
                token.stringValue = value;
                return token;
            }
            if (current == '\\') {
                advance();
                if (pos_ >= source_.size()) break;
                char escaped = source_[pos_++];
                switch (escaped) {
                    case 'n': value.push_back('\n'); break;
                    case 't': value.push_back('\t'); break;
                    case 'r': value.push_back('\r'); break;
                    case '\\': value.push_back('\\'); break;
                    case '"': value.push_back('"'); break;
                    case '\'': value.push_back('\''); break;
                    case '0': value.push_back('\0'); break;
                    case 'a': value.push_back('\a'); break;
                    case 'b': value.push_back('\b'); break;
                    case 'f': value.push_back('\f'); break;
                    case 'v': value.push_back('\v'); break;
                    default: value.push_back(escaped); break;
                }
                continue;
            }
            value.push_back(current);
            advance();
        }
        throw ParseError("Unclosed string at line " + std::to_string(line));
    }

    if (c == '?') {
        advance();
        return makeToken(TokenType::Question, line, column);
    }
    if (c == '+') { advance(); return makeToken(TokenType::Plus, line, column); }
    if (c == '-') { advance(); return makeToken(TokenType::Minus, line, column); }
    if (c == '*') { advance(); return makeToken(TokenType::Star, line, column); }
    if (c == '/') { advance(); return makeToken(TokenType::Slash, line, column); }
    if (c == '%') { advance(); return makeToken(TokenType::Percent, line, column); }
    if (c == '^') { advance(); return makeToken(TokenType::Caret, line, column); }
    if (c == '=') {
        advance();
        if (peek() == '=') {
            advance();
            return makeToken(TokenType::EqEq, line, column);
        }
        return makeToken(TokenType::Assign, line, column);
    }
    if (c == '~') {
        advance();
        if (peek() == '=') {
            advance();
            return makeToken(TokenType::Ne, line, column);
        }
        throw ParseError("Unknown character '~' at line " + std::to_string(line));
    }
    if (c == '<') {
        advance();
        if (peek() == '=') {
            advance();
            return makeToken(TokenType::Le, line, column);
        }
        return makeToken(TokenType::Lt, line, column);
    }
    if (c == '>') {
        advance();
        if (peek() == '=') {
            advance();
            return makeToken(TokenType::Ge, line, column);
        }
        return makeToken(TokenType::Gt, line, column);
    }
    if (c == '.') {
        if (peek(1) == '.') {
            advance();
            advance();
            return makeToken(TokenType::Concat, line, column);
        }
        throw ParseError("Unexpected '.' at line " + std::to_string(line));
    }
    if (c == '(') { advance(); return makeToken(TokenType::LParen, line, column); }
    if (c == ')') { advance(); return makeToken(TokenType::RParen, line, column); }
    if (c == ',') { advance(); return makeToken(TokenType::Comma, line, column); }
    if (c == ';') { advance(); return makeToken(TokenType::Semicolon, line, column); }

    throw ParseError(std::string("Unknown character '") + c + "' at line " + std::to_string(line));
}

}