#include "include/lexer.h"
#include <cctype>
#include <cstdlib>

namespace viper {

Lexer::Lexer(std::FILE* in) : in_(in) {}

int Lexer::getTok() {
    while (std::isspace(LastChar_)) LastChar_ = std::getc(in_);

    if (std::isalpha(LastChar_)) {
        IdentifierStr_ = LastChar_;
        while (std::isalnum(LastChar_ = std::getc(in_)))
            IdentifierStr_ += LastChar_;

        if (IdentifierStr_ == "function") return token_function;
        if (IdentifierStr_ == "extern")   return token_extern;
        return token_identifier;
    }

    if (std::isdigit(LastChar_) || LastChar_ == '.') {
        std::string NumStr;
        do {
            NumStr += static_cast<char>(LastChar_);
            LastChar_ = std::getc(in_);
        } while (std::isdigit(LastChar_) || LastChar_ == '.');

        NumVal_ = std::strtod(NumStr.c_str(), nullptr);
        return token_number;
    }

    if (LastChar_ == '#') {
        do LastChar_ = std::getc(in_);
        while (LastChar_ != EOF && LastChar_ != '\n' && LastChar_ != '\r');
        if (LastChar_ == EOF) return token_eof;
        return getTok();
    }

    int ThisChar = LastChar_;
    LastChar_ = std::getc(in_);
    return ThisChar;
}

}