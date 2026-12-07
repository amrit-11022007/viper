#include <cstdio>
#include <string>
#include <unistd.h>

#include "viper/lexer/lexer.h"
#include "viper/parser/parser.h"

int main(int argc, char* argv[]) {
    std::FILE* input = stdin;
    bool closeInput = false; /* Do not close stdin when Viper finishes. */
    bool interactive = isatty(fileno(stdin)) != 0; /* Enable REPL prompts only for terminal input. */

    if (argc > 1) {
        std::string arg = argv[1];
        if (arg == "-h" || arg == "--help") {
            std::printf("Usage: %s [source-file]\n", argv[0]);
            return 0;
        }

        input = std::fopen(argv[1], "r");
        if (!input) {
            std::fprintf(stderr, "Error: could not open file '%s'\n", argv[1]);
            return 1;
        }
        closeInput = true;
        interactive = false;
    }

    viper::Lexer lexer(input);
    viper::Parser parser(lexer, stdout, stderr);
    parser.mainLoop(interactive);

    if (closeInput) {
        std::fclose(input);
    }

    return parser.errorCount() > 0 ? 1 : 0;
}
