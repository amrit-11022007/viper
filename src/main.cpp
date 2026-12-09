#include <cstdio>
#include <exception>
#include <string>
#include <unistd.h>

#include <llvm/Support/Error.h>

#include "viper/jit/jit.h"
#include "viper/lexer/lexer.h"
#include "viper/parser/parser.h"

int main(int argc, char* argv[]) {
    std::FILE* input = stdin;
    bool closeInput = false; /* Do not close stdin when Viper finishes. */
    bool interactive = isatty(fileno(stdin)) != 0; /* Enable REPL prompts only for terminal input. */

    if (argc > 1) {
        if (argc > 2) {
            std::fprintf(stderr, "Usage: %s [source-file]\n", argv[0]);
            return 1;
        }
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

    int exitCode = 0;
    try {
        viper::ViperJIT jit;
        viper::Lexer lexer(input);
        viper::Parser parser(lexer, stdout, stderr, &jit);
        parser.mainLoop(interactive);

        if (parser.errorCount() > 0) {
            exitCode = 1;
        } else if (!parser.hasEvaluatedTopLevel() &&
                   parser.hasDefinedFunction("main") &&
                   parser.definedFunctionArity("main") == 0) {
            /* If a file defines `fn main()` without top-level expressions, run it. */
            auto result = jit.runMain();
            if (!result) {
                std::fprintf(stderr, "JIT error: %s\n",
                             llvm::toString(result.takeError()).c_str());
                exitCode = 1;
            } else {
                std::printf("Evaluated to %.15g\n", *result);
            }
        }
    } catch (const std::exception& ex) {
        std::fprintf(stderr, "Fatal JIT initialization error: %s\n", ex.what());
        exitCode = 1;
    }

    if (closeInput) {
        std::fclose(input);
    }

    return exitCode;
}
