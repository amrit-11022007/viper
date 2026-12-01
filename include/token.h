#pragma once

namespace viper {

enum Token {
    token_eof        = -1,
    token_function   = -2,
    token_extern     = -3,
    token_identifier = -4,
    token_number     = -5,
};

} // namespace viper
