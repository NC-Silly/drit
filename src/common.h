#pragma once

#include <cctype>
#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace drit {

const double kPi = 3.14159265358979323846;

enum TokenType {
    End,
    Identifier,
    Number,
    String,
    Question,
    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Caret,
    Concat,
    EqEq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
    Assign,
    LParen,
    RParen,
    Comma,
    Semicolon,
    NewKw,
    FunctionKw,
    EndKw,
    IfKw,
    ThenKw,
    ElseifKw,
    ElseKw,
    WhileKw,
    DoKw,
    ForKw,
    ReturnKw,
    AndKw,
    OrKw,
    NotKw,
    TrueKw,
    FalseKw,
    NilKw
};

struct Token {
    TokenType type = TokenType::End;
    std::string text;
    double number = 0;
    std::string stringValue;
    int line = 1;
    int column = 1;
};

class ParseError : public std::runtime_error {
public:
    explicit ParseError(const std::string& message) : std::runtime_error(message) {}
};

class RuntimeError : public std::runtime_error {
public:
    explicit RuntimeError(const std::string& message) : std::runtime_error(message) {}
};

inline std::string trim(const std::string& value) {
    size_t begin = 0;
    while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin]))) ++begin;
    size_t end = value.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1]))) --end;
    return value.substr(begin, end - begin);
}

inline bool isIdentifierStart(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}

inline bool isProseLine(const std::string& line) {
    std::string trimmed = trim(line);
    if (trimmed.rfind("and ", 0) != 0) return false;
    std::string rest = trimmed.substr(4);
    if (rest.empty()) return false;
    bool hasWord = false;
    for (char c : rest) {
        if (std::isspace(static_cast<unsigned char>(c))) continue;
        if (!std::isalpha(static_cast<unsigned char>(c)) && c != '_') return false;
        hasWord = true;
    }
    return hasWord;
}

inline std::string prepareSource(std::string source) {
    std::istringstream input(source);
    std::ostringstream output;
    std::string line;
    bool first = true;
    while (std::getline(input, line)) {
        if (!first) output << '\n';
        if (isProseLine(line)) output << "-- prose\n";
        else output << line;
        first = false;
    }
    if (!source.empty() && source.back() != '\n') output << '\n';
    return output.str();
}

}