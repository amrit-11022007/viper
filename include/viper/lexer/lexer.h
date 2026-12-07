#pragma once

#include <cstdio>
#include <string>

namespace viper {

/*
 * Pulls characters from a FILE* stream and groups them into Viper tokens.
 * Single-character tokens are returned as their ASCII code; keywords, literals,
 * and multi-character operators use negative values from Token / LogicalOperatorToken.
 */
class Lexer {
public:
    explicit Lexer(std::FILE* in = stdin);

    /* Advances the stream to the next token (Token enum value or raw ASCII char). */
    int getTok();

    /* Valid immediately after getTok() returns token_identifier or token_number. */
    const std::string& identifier() const { return IdentifierStr_; }
    double number() const { return NumVal_; }

    /* Rebinds the lexer to a new stream and resets lookahead state. */
    void setInput(std::FILE* in);

private:
    std::FILE* in_;
    int LastChar_ = ' '; /* 1-char lookahead, initialized to whitespace to prime getTok(). */
    std::string IdentifierStr_;
    double NumVal_ = 0.0;
};

} // namespace viper
