#pragma once

namespace viper {

/*
 * Negative values distinguish keywords, EOF, and literals from single-character
 * ASCII tokens (such as '+', '-', '(', '{', ';').
 */
enum Token {
    token_eof        = -1,
    token_function   = -2, /* 'fn' keyword */
    token_extern     = -3, /* 'extern' keyword */
    token_identifier = -4,
    token_number     = -5,
    token_string     = -13,
    token_return     = -6, /* 'return' keyword */
    token_var        = -7, /* 'var' keyword */
    token_if         = -8, /* 'if' keyword */
    token_else       = -9, /* 'else' keyword */
    token_while      = -10,/* 'while' keyword */
    token_for        = -11,/* 'for' keyword */
    token_do         = -12,/* 'do' keyword */
    token_error      = -14 /* lexical error (e.g. unterminated string) */
};

/*
 * Multi-character comparison and logical operators produced by the lexer.
 */
enum LogicalOperatorToken {
    token_less_equal    = -40, /* <= */
    token_greater_equal = -41, /* >= */
    token_equal         = -42, /* == */
    token_not_equal     = -43, /* != */
    token_logical_and   = -44, /* && */
    token_logical_or    = -45, /* || */
    token_spaceship     = -46  /* <=> */
};

} // namespace viper
