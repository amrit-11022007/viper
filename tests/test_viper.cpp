#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

#include <llvm/IR/Function.h>

#include "ast.h"
#include "lexer.h"
#include "parser.h"
#include "token.h"
#include "utils.h"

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

void testLexerTokens() {
    std::FILE* f = makeStringFile(
        "# comment line\n"
        "function fib(x) x + 1.25;\n"
        "extern sin(x);\n"
        ".5 + foo_bar / 2\n");
    viper::Lexer lexer(f);

    assert(lexer.getTok() == viper::token_function);
    assert(lexer.getTok() == viper::token_identifier);
    assert(lexer.identifier() == "fib");
    assert(lexer.getTok() == '(');
    assert(lexer.getTok() == viper::token_identifier);
    assert(lexer.identifier() == "x");
    assert(lexer.getTok() == ')');
    assert(lexer.getTok() == viper::token_identifier);
    assert(lexer.identifier() == "x");
    assert(lexer.getTok() == '+');
    assert(lexer.getTok() == viper::token_number);
    assert(std::fabs(lexer.number() - 1.25) < 1e-9);
    assert(lexer.getTok() == ';');

    assert(lexer.getTok() == viper::token_extern);
    assert(lexer.getTok() == viper::token_identifier);
    assert(lexer.identifier() == "sin");
    assert(lexer.getTok() == '(');
    assert(lexer.getTok() == viper::token_identifier);
    assert(lexer.identifier() == "x");
    assert(lexer.getTok() == ')');
    assert(lexer.getTok() == ';');

    assert(lexer.getTok() == viper::token_number);
    assert(std::fabs(lexer.number() - 0.5) < 1e-9);
    assert(lexer.getTok() == '+');
    assert(lexer.getTok() == viper::token_identifier);
    assert(lexer.identifier() == "foo_bar");
    assert(lexer.getTok() == '/');
    assert(lexer.getTok() == viper::token_number);
    assert(std::fabs(lexer.number() - 2.0) < 1e-9);
    assert(lexer.getTok() == viper::token_eof);

    std::fclose(f);
}

void testParserPrecedenceAndAst() {
    std::FILE* f = makeStringFile("1 + 2 * 3 - 4 / 2 < 10");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.getNextToken();
    auto fn = parser.parseTopLevelExpression();
    assert(fn != nullptr);
    assert(parser.errorCount() == 0);
    assert(fn->getProto()->getName() == "__anon_expr");

    auto* root = dynamic_cast<const viper::BinaryExpressionAST*>(fn->getBodyConst());
    assert(root != nullptr);
    assert(root->getOp() == '<');

    llvm::Function* irFn = fn->codegen(parser.codegen());
    assert(irFn != nullptr);
    std::string ir = parser.codegen().dumpIR();
    // IRBuilder constant-folds pure ConstantFP expressions (1 + 6 - 2 < 10 => 1.0).
    assert(ir.find("ret double 1.000000e+00") != std::string::npos);

    // Non-constant arguments emit full arithmetic and comparison IR instructions.
    std::FILE* f2 = makeStringFile("function expr(a b c d) a + b * c - d / 2 < 10;");
    viper::Lexer lexer2(f2);
    viper::Parser parser2(lexer2, devNull, devNull);
    parser2.mainLoop(false);
    assert(parser2.errorCount() == 0);
    std::string ir2 = parser2.codegen().dumpIR();
    assert(ir2.find("fmul double %b, %c") != std::string::npos);
    assert(ir2.find("fadd double %a, %multmp") != std::string::npos);
    assert(ir2.find("fdiv double %d, 2.000000e+00") != std::string::npos);
    assert(ir2.find("fsub double %addtmp, %divtmp") != std::string::npos);
    assert(ir2.find("fcmp ult double %subtmp, 1.000000e+01") != std::string::npos);
    assert(ir2.find("uitofp i1 %cmptmp to double") != std::string::npos);

    std::fclose(f2);
    std::fclose(f);
    std::fclose(devNull);
}

void testCodegenExternAndFunction() {
    std::FILE* f = makeStringFile(
        "extern cos(x);\n"
        "extern pair(x y);\n"
        "function pair(a b) a + cos(b);\n");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.mainLoop(false);
    assert(parser.errorCount() == 0);

    std::string ir = parser.codegen().dumpIR();
    assert(ir.find("declare double @cos(double)") != std::string::npos);
    assert(ir.find("define double @pair(double %a, double %b)") != std::string::npos);
    assert(ir.find("call double @cos(double %b)") != std::string::npos);

    std::fclose(f);
    std::fclose(devNull);
}

void testMultipleTopLevelExpressions() {
    std::FILE* f = makeStringFile("1 + 2;\n3 * 4;\n5 < 6;\n");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.mainLoop(false);
    assert(parser.errorCount() == 0);

    std::fclose(f);
    std::fclose(devNull);
}

void testParseAndCodegenErrors() {
    std::FILE* f = makeStringFile(
        "function bad(x 123) x;\n"
        "(1 + 2;\n"
        "function undefVar(x) y;\n"
        "function dup(x) x;\n"
        "function dup(x) x + 1;\n"
        "unknownFn(1);\n"
        "dup(1, 2);\n");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.mainLoop(false);
    assert(parser.errorCount() >= 6);

    std::fclose(f);
    std::fclose(devNull);
}

} // namespace

int main() {
    testLexerTokens();
    testParserPrecedenceAndAst();
    testCodegenExternAndFunction();
    testMultipleTopLevelExpressions();
    testParseAndCodegenErrors();
    std::printf("All Viper tests passed.\n");
    return 0;
}
