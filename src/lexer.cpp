#include "lexer.h"
#include <cctype>
#include <cstdlib>

namespace viper {

Lexer::Lexer(std::FILE* in) : in_(in) {}

void Lexer::setInput(std::FILE* in) {
    in_ = in;
    LastChar_ = ' ';
    IdentifierStr_.clear();
    NumVal_ = 0.0;
}

int Lexer::getTok() {
    while (true) {
        while (LastChar_ != EOF &&
               std::isspace(static_cast<unsigned char>(LastChar_))) {
            LastChar_ = std::getc(in_);
        }

        if (LastChar_ == '#') {
            do {
                LastChar_ = std::getc(in_);
            } while (LastChar_ != EOF && LastChar_ != '\n' && LastChar_ != '\r');

            if (LastChar_ == EOF) {
                return token_eof;
            }
            continue;
        }
        break;
    }

    if (LastChar_ == EOF) {
        return token_eof;
    }

    if (std::isalpha(static_cast<unsigned char>(LastChar_)) || LastChar_ == '_') {
        IdentifierStr_ = static_cast<char>(LastChar_);
        while ((LastChar_ = std::getc(in_)) != EOF &&
               (std::isalnum(static_cast<unsigned char>(LastChar_)) || LastChar_ == '_')) {
            IdentifierStr_ += static_cast<char>(LastChar_);
        }

        if (IdentifierStr_ == "function") return token_function;
        if (IdentifierStr_ == "extern")   return token_extern;
        return token_identifier;
    }

    if (std::isdigit(static_cast<unsigned char>(LastChar_)) || LastChar_ == '.') {
        std::string NumStr;
        bool seenDot = false;
        while (LastChar_ != EOF &&
               (std::isdigit(static_cast<unsigned char>(LastChar_)) ||
                (LastChar_ == '.' && !seenDot))) {
            if (LastChar_ == '.') {
                seenDot = true;
            }
            NumStr += static_cast<char>(LastChar_);
            LastChar_ = std::getc(in_);
        }

        if (NumStr == ".") {
            return '.';
        }

        NumVal_ = std::strtod(NumStr.c_str(), nullptr);
        return token_number;
    }

    int ThisChar = LastChar_;
    LastChar_ = std::getc(in_);
    return ThisChar;
}

} // namespace viper
