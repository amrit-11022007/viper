#include "viper/lexer/lexer.h"

#include <cctype>
#include <cstdlib>

#include "viper/lexer/token.h"

namespace viper {

Lexer::Lexer(std::FILE* in) : in_(in) {}

void Lexer::setInput(std::FILE* in) {
    in_ = in;
    LastChar_ = ' ';
    IdentifierStr_.clear();
    StringVal_.clear();
    NumVal_ = 0.0;
}

int Lexer::getTok() {
    /*
     * Skip whitespace and '#' line comments before inspecting the next token.
     */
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

    /* Identifier or keyword: [a-zA-Z_][a-zA-Z0-9_]* */
    if (std::isalpha(static_cast<unsigned char>(LastChar_)) || LastChar_ == '_') {
        IdentifierStr_ = static_cast<char>(LastChar_);
        while ((LastChar_ = std::getc(in_)) != EOF &&
               (std::isalnum(static_cast<unsigned char>(LastChar_)) || LastChar_ == '_')) {
            IdentifierStr_ += static_cast<char>(LastChar_);
        }

        /*
         * Map reserved Viper keywords; all other identifiers fall through as
         * variable or function names.
         */
        if (IdentifierStr_ == "fn") return token_function;
        if (IdentifierStr_ == "extern") return token_extern;
        if (IdentifierStr_ == "return") return token_return;
        if (IdentifierStr_ == "var") return token_var;
        if (IdentifierStr_ == "if") return token_if;
        if (IdentifierStr_ == "else") return token_else;
        if (IdentifierStr_ == "while") return token_while;
        if (IdentifierStr_ == "for") return token_for;
        if (IdentifierStr_ == "do") return token_do;
        return token_identifier;
    }

    /*
     * Numeric literal: allows at most one decimal point; a bare '.' falls
     * through as a single-character token.
     */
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

    /* String literal: "..." with basic C-style escape sequences. */
    if (LastChar_ == '"') {
        StringVal_.clear();
        LastChar_ = std::getc(in_);
        while (LastChar_ != EOF && LastChar_ != '"') {
            if (LastChar_ == '\\') {
                LastChar_ = std::getc(in_);
                if (LastChar_ == EOF) {
                    return token_error;
                }
                switch (LastChar_) {
                    case 'n': StringVal_ += '\n'; break;
                    case 't': StringVal_ += '\t'; break;
                    case 'r': StringVal_ += '\r'; break;
                    case '\\': StringVal_ += '\\'; break;
                    case '"': StringVal_ += '"'; break;
                    default: StringVal_ += static_cast<char>(LastChar_); break;
                }
                LastChar_ = std::getc(in_);
            } else {
                StringVal_ += static_cast<char>(LastChar_);
                LastChar_ = std::getc(in_);
            }
        }
        if (LastChar_ != '"') {
            return token_error;
        }
        LastChar_ = std::getc(in_);
        return token_string;
    }

    /* Multi-character comparison and logical operators. */
    int ThisChar = LastChar_;
    LastChar_ = std::getc(in_);

    if (ThisChar == '<' && LastChar_ == '=') {
        LastChar_ = std::getc(in_);
        return token_less_equal;
    }
    if (ThisChar == '>' && LastChar_ == '=') {
        LastChar_ = std::getc(in_);
        return token_greater_equal;
    }
    if (ThisChar == '=' && LastChar_ == '=') {
        LastChar_ = std::getc(in_);
        return token_equal;
    }
    if (ThisChar == '!' && LastChar_ == '=') {
        LastChar_ = std::getc(in_);
        return token_not_equal;
    }
    if (ThisChar == '&' && LastChar_ == '&') {
        LastChar_ = std::getc(in_);
        return token_logical_and;
    }
    if (ThisChar == '|' && LastChar_ == '|') {
        LastChar_ = std::getc(in_);
        return token_logical_or;
    }

    /* Any other character is returned directly as its ASCII token code. */
    return ThisChar;
}

} // namespace viper
