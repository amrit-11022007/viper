#pragma once

#include <cstdio>
#include <string>
#include "token.h"

namespace viper {

class Lexer {
public:
    explicit Lexer(std::FILE* in = stdin);

    // Returns one of the Token enum values, or an ASCII char for
    // single-character tokens like '+', '(', ';', etc.
    int getTok();

    // Last identifier / number recognized (valid after the
    // corresponding getTok() return value).
    const std::string& identifier() const { return IdentifierStr_; }
    double number() const { return NumVal_; }

    void setInput(std::FILE* in);

private:
    std::FILE* in_;
    int LastChar_ = ' ';
    std::string IdentifierStr_;
    double NumVal_ = 0.0;
};

} // namespace viper
