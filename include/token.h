#pragma once

namespace viper {

// Negative values distinguish keywords/EOF/literals from single-char ASCII tokens (e.g. '+', '(').
enum Token {
    token_eof        = -1,
    token_function   = -2, // 'fn' keyword
    token_extern     = -3, // 'extern' keyword
    token_identifier = -4,
    token_number     = -5,
    token_return     = -6, // 'return' keyword
    token_var        = -7, // var keyword
};

} // namespace viper
