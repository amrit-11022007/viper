#include <cassert>
#include <iostream>
#include <sstream>
#include <string>

#include "runtime/runtime.h"

int main() {
    std::ostringstream output;
    std::istringstream input("42.5\nhello world\n");
    std::streambuf* originalOut = std::cout.rdbuf(output.rdbuf());
    std::streambuf* originalIn = std::cin.rdbuf(input.rdbuf());

    viper_emit_number(3.5);
    viper_emit_string("ready");

    assert(viper_absorb_number("number?") == 42.5);
    char* text = viper_absorb_string("text?");

    std::cout.rdbuf(originalOut);
    std::cin.rdbuf(originalIn);

    assert(text != nullptr);
    assert(std::string(text) == "hello world");
    assert(output.str() == "3.5\nready\nnumber? text? ");
}
