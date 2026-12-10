#include <cassert>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/Error.h>

#include "viper/jit/jit.h"
#include "viper/lexer/lexer.h"
#include "viper/parser/parser.h"

namespace {

std::FILE* makeStringFile(const std::string& content) {
    std::FILE* f = std::tmpfile();
    assert(f != nullptr);
    if (!content.empty()) {
        std::fwrite(content.data(), 1, content.size(), f);
        std::rewind(f);
    }
    return f;
}

std::string readStringFile(std::FILE* f) {
    std::fflush(f);
    std::fseek(f, 0, SEEK_END);
    long size = std::ftell(f);
    assert(size >= 0);
    std::rewind(f);
    std::string content(static_cast<std::size_t>(size), '\0');
    assert(std::fread(content.data(), 1, content.size(), f) == content.size());
    return content;
}

void testJITArithmeticAndTopLevelExpressions() {
    std::FILE* f = makeStringFile(
        "1 + 2 * 3;\n"
        "(10 - 4) / 2;\n"
        "5 < 10 && 3 == 3;\n"
        "!0;\n");
    std::FILE* out = makeStringFile("");
    std::FILE* err = makeStringFile("");

    viper::ViperJIT jit;
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, out, err, &jit);
    parser.mainLoop(false);

    assert(parser.errorCount() == 0);
    assert(parser.hasEvaluatedTopLevel());

    std::string output = readStringFile(out);
    assert(output.find("Evaluated to 7\n") != std::string::npos);
    assert(output.find("Evaluated to 3\n") != std::string::npos);
    assert(output.find("Evaluated to 1\n") != std::string::npos);

    std::fclose(f);
    std::fclose(out);
    std::fclose(err);
}

void testJITFunctionsControlFlowAndRecursion() {
    std::FILE* f = makeStringFile(
        "fn fib(n) {\n"
        "    if (n < 2) { return n; }\n"
        "    return fib(n - 1) + fib(n - 2);\n"
        "}\n"
        "fn sumTo(n) {\n"
        "    var acc = 0;\n"
        "    for (var i = 1; i <= n; i = i + 1) {\n"
        "        acc = acc + i;\n"
        "    }\n"
        "    return acc;\n"
        "}\n"
        "fn doCount(n) {\n"
        "    var c = 0;\n"
        "    do {\n"
        "        c = c + 1;\n"
        "    } while (c < n);\n"
        "    return c;\n"
        "}\n"
        "fib(10);\n"
        "sumTo(5);\n"
        "doCount(4);\n");
    std::FILE* out = makeStringFile("");
    std::FILE* err = makeStringFile("");

    viper::ViperJIT jit;
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, out, err, &jit);
    parser.mainLoop(false);

    assert(parser.errorCount() == 0);
    std::string output = readStringFile(out);
    assert(output.find("Evaluated to 55\n") != std::string::npos);
    assert(output.find("Evaluated to 15\n") != std::string::npos);
    assert(output.find("Evaluated to 4\n") != std::string::npos);

    std::fclose(f);
    std::fclose(out);
    std::fclose(err);
}

void testJITGlobalsAndExterns() {
    std::FILE* f = makeStringFile(
        "extern cos(x);\n"
        "var counter = 10;\n"
        "var label = \"ok\";\n"
        "fn bump(delta) {\n"
        "    var tmp = label;\n"
        "    tmp = \"next\";\n"
        "    counter = counter + delta;\n"
        "    return counter;\n"
        "}\n"
        "cos(0);\n"
        "counter;\n"
        "bump(5);\n"
        "counter;\n");
    std::FILE* out = makeStringFile("");
    std::FILE* err = makeStringFile("");

    viper::ViperJIT jit;
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, out, err, &jit);
    parser.mainLoop(false);

    assert(parser.errorCount() == 0);
    std::string output = readStringFile(out);
    assert(output.find("Evaluated to 1\n") != std::string::npos);
    assert(output.find("Evaluated to 10\n") != std::string::npos);
    assert(output.find("Evaluated to 15\n") != std::string::npos);

    std::fclose(f);
    std::fclose(out);
    std::fclose(err);
}

void testJITRuntimeFunctions() {
    std::FILE* f = makeStringFile(
        "sqrt(9)\n"
        "sin(0)\n"
        "cos(0)\n"
        "pow(2, 3)\n"
        "abs(0 - 7)\n");
    std::FILE* out = makeStringFile("");
    std::FILE* err = makeStringFile("");

    viper::ViperJIT jit;
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, out, err, &jit);
    parser.mainLoop(false);

    assert(parser.errorCount() == 0);
    std::string output = readStringFile(out);
    assert(output.find("Evaluated to 3\n") != std::string::npos);
    assert(output.find("Evaluated to 0\n") != std::string::npos);
    assert(output.find("Evaluated to 1\n") != std::string::npos);
    assert(output.find("Evaluated to 8\n") != std::string::npos);
    assert(output.find("Evaluated to 7\n") != std::string::npos);

    std::fclose(f);
    std::fclose(out);
    std::fclose(err);
}

void testJITUnifiedIOFunctions() {
    std::FILE* f = makeStringFile(
        "fn main() {\n"
        "    emit(\"hello\");\n"
        "    emit(42);\n"
        "    var number = absorb(\"number?\");\n"
        "    var text = absorb(\"text?\", \"string\");\n"
        "    emit(text);\n"
        "    return number;\n"
        "}\n");
    std::FILE* out = makeStringFile("");
    std::FILE* err = makeStringFile("");
    std::istringstream input("42\nhello world\n");
    std::ostringstream runtimeOutput;
    std::streambuf* originalIn = std::cin.rdbuf(input.rdbuf());
    std::streambuf* originalOut = std::cout.rdbuf(runtimeOutput.rdbuf());

    viper::ViperJIT jit;
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, out, err, &jit);
    parser.mainLoop(false);

    assert(parser.errorCount() == 0);
    auto result = jit.runMain();
    assert(static_cast<bool>(result));
    assert(std::fabs(*result - 42.0) < 1e-9);

    std::cin.rdbuf(originalIn);
    std::cout.rdbuf(originalOut);
    assert(runtimeOutput.str() ==
           "hello\n42\nnumber? text? hello world\n");

    std::fclose(f);
    std::fclose(out);
    std::fclose(err);
}

void testJITRunMain() {
    std::FILE* f = makeStringFile(
        "var base = 40;\n"
        "fn main() {\n"
        "    return base + 2;\n"
        "}\n");
    std::FILE* out = makeStringFile("");
    std::FILE* err = makeStringFile("");

    viper::ViperJIT jit;
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, out, err, &jit);
    parser.mainLoop(false);

    assert(parser.errorCount() == 0);
    assert(!parser.hasEvaluatedTopLevel());
    assert(parser.hasDefinedFunction("main"));
    assert(parser.definedFunctionArity("main") == 0);

    auto res = jit.runMain();
    assert(static_cast<bool>(res));
    assert(std::fabs(*res - 42.0) < 1e-9);

    std::fclose(f);
    std::fclose(out);
    std::fclose(err);
}

void testJITErrorRecoveryAndNullSafety() {
    viper::ViperJIT jit;

    /* Null module/context checks must return an Error cleanly without crashing. */
    auto errNull = jit.addModule(nullptr, nullptr);
    assert(static_cast<bool>(errNull));
    llvm::consumeError(std::move(errNull));

    auto evalNull = jit.evalModule(nullptr, nullptr);
    assert(!evalNull);
    llvm::consumeError(evalNull.takeError());

    auto missingMain = jit.runMain();
    assert(!missingMain);
    llvm::consumeError(missingMain.takeError());

    /* Missing external symbol must clean up __anon_expr so later expressions still run. */
    std::FILE* f = makeStringFile(
        "extern definitely_missing_symbol(x);\n"
        "definitely_missing_symbol(1);\n"
        "6 * 7;\n"
        "fn dup(x) { return x; }\n"
        "fn dup(x) { return x + 1; }\n"
        "dup(9);\n");
    std::FILE* out = makeStringFile("");
    std::FILE* err = makeStringFile("");

    viper::Lexer lexer(f);
    viper::Parser parser(lexer, out, err, &jit);
    parser.mainLoop(false);

    assert(parser.errorCount() == 2);
    std::string output = readStringFile(out);
    assert(output.find("Evaluated to 42\n") != std::string::npos);
    assert(output.find("Evaluated to 9\n") != std::string::npos);

    std::fclose(f);
    std::fclose(out);
    std::fclose(err);
}

} // namespace

int main() {
    testJITArithmeticAndTopLevelExpressions();
    testJITFunctionsControlFlowAndRecursion();
    testJITGlobalsAndExterns();
    testJITRuntimeFunctions();
    testJITUnifiedIOFunctions();
    testJITRunMain();
    testJITErrorRecoveryAndNullSafety();
    std::printf("All Viper JIT tests passed.\n");
    return 0;
}
