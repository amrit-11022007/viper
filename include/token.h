#pragma once

namespace viper {

// Negative values distinguish keywords/EOF/literals from single-char ASCII tokens (e.g. '+', '(').
enum Token {
    token_eof        = -1,
    token_function   = -2,
    token_extern     = -3,
    token_identifier = -4,
    token_number     = -5,
};

} // namespace viper
