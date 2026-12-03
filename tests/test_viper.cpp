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

void testLexerTokens() {
    std::FILE* f = makeStringFile(
        "# comment line\n"
        "fn fib(x) x + 1.25;\n"
        "extern sin(x);\n"
        "return .5 + foo_bar / 2\n");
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

    assert(lexer.getTok() == viper::token_return);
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

    const viper::BlockAST* body = fn->getBodyConst();
    assert(body != nullptr);
    assert(body->getStatements().size() == 1);
    auto* retStmt = dynamic_cast<const viper::ReturnStatementAST*>(
        body->getStatements()[0].get());
    assert(retStmt != nullptr);
    auto* root = dynamic_cast<const viper::BinaryExpressionAST*>(
        retStmt->getValueConst());
    assert(root != nullptr);
    assert(root->getOp() == '<');

    llvm::Function* irFn = fn->codegen(parser.codegen());
    assert(irFn != nullptr);
    std::string ir = parser.codegen().dumpIR();
    // IRBuilder constant-folds pure ConstantFP expressions (1 + 6 - 2 < 10 => 1.0).
    assert(ir.find("ret double 1.000000e+00") != std::string::npos);

    // Non-constant arguments emit alloca/load slots plus full arithmetic and comparison IR.
    std::FILE* f2 = makeStringFile(
        "fn expr(a, b, c, d) {\n"
        "    return a + b * c - d / 2 < 10;\n"
        "}\n");
    viper::Lexer lexer2(f2);
    viper::Parser parser2(lexer2, devNull, devNull);
    parser2.mainLoop(false);
    assert(parser2.errorCount() == 0);
    std::string ir2 = parser2.codegen().dumpIR();
    assert(ir2.find("alloca double") != std::string::npos);
    assert(ir2.find("load double, ptr") != std::string::npos);
    assert(ir2.find("fmul double") != std::string::npos);
    assert(ir2.find("fadd double") != std::string::npos);
    assert(ir2.find("fdiv double") != std::string::npos);
    assert(ir2.find("2.000000e+00") != std::string::npos);
    assert(ir2.find("fsub double") != std::string::npos);
    assert(ir2.find("fcmp ult double") != std::string::npos);
    assert(ir2.find("1.000000e+01") != std::string::npos);
    assert(ir2.find("uitofp i1 %cmptmp to double") != std::string::npos);

    std::fclose(f2);
    std::fclose(f);
    std::fclose(devNull);
}

void testCodegenExternAndFunction() {
    std::FILE* f = makeStringFile(
        "extern cos(x);\n"
        "extern pair(x, y);\n"
        "fn pair(a, b) {\n"
        "    return a + cos(b);\n"
        "}\n"
        "fn answer() {\n"
        "    return 42;\n"
        "}\n"
        "fn compute(a, b) {\n"
        "    x = a + b;\n"
        "    x = x * 2;\n"
        "    return x;\n"
        "}\n"
        "fn declared() {\n"
        "    var x = 10;\n"
        "    x = x + 0.5;\n"
        "    return x;\n"
        "}\n"
        "fn noop() {\n"
        "}\n");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.mainLoop(false);
    assert(parser.errorCount() == 0);

    std::string ir = parser.codegen().dumpIR();
    assert(ir.find("declare double @cos(double)") != std::string::npos);
    assert(ir.find("define double @pair(double %a, double %b)") != std::string::npos);
    assert(ir.find("call double @cos(double") != std::string::npos);
    assert(ir.find("define double @answer()") != std::string::npos);
    assert(ir.find("ret double 4.200000e+01") != std::string::npos);
    assert(ir.find("define double @compute(double %a, double %b)") != std::string::npos);
    assert(ir.find("define double @declared()") != std::string::npos);
    assert(ir.find("alloca double, align 8") != std::string::npos);
    assert(ir.find("store double 1.000000e+01") != std::string::npos);
    assert(ir.find("fadd double") != std::string::npos);
    assert(ir.find("define double @noop()") != std::string::npos);
    assert(ir.find("ret double 0.000000e+00") != std::string::npos);

    std::fclose(f);
    std::fclose(devNull);
}

void testStatementsAndBlocks() {
    std::FILE* devNull = makeStringFile("");
    viper::ErrorLogger logger(devNull);
    viper::CodegenContext ctx(logger);

    // Local assignment, reassignment, and explicit return inside a BlockAST.
    std::vector<std::unique_ptr<viper::StatementAST>> stmts;
    stmts.push_back(std::make_unique<viper::AssignmentStatementAST>(
        "x", std::make_unique<viper::NumberExpressionAST>(3.0)));
    stmts.push_back(std::make_unique<viper::AssignmentStatementAST>(
        "x", std::make_unique<viper::BinaryExpressionAST>(
                 '+',
                 std::make_unique<viper::VariableExpressionAST>("x"),
                 std::make_unique<viper::NumberExpressionAST>(4.0))));
    stmts.push_back(std::make_unique<viper::ReturnStatementAST>(
        std::make_unique<viper::VariableExpressionAST>("x")));

    auto fn = std::make_unique<viper::FunctionAST>(
        std::make_unique<viper::PrototypeAST>("assign_fn", std::vector<std::string>{}),
        std::make_unique<viper::BlockAST>(std::move(stmts)));
    assert(fn->codegen(ctx) != nullptr);
    assert(logger.errorCount() == 0);

    std::string ir = ctx.dumpIR();
    assert(ir.find("define double @assign_fn()") != std::string::npos);
    assert(ir.find("store double 3.000000e+00, ptr %x") != std::string::npos);
    assert(ir.find("ret double") != std::string::npos);

    // Empty block gets an implicit `ret double 0.0`.
    auto emptyFn = std::make_unique<viper::FunctionAST>(
        std::make_unique<viper::PrototypeAST>("empty_fn", std::vector<std::string>{}),
        std::make_unique<viper::BlockAST>(std::vector<std::unique_ptr<viper::StatementAST>>{}));
    assert(emptyFn->codegen(ctx) != nullptr);
    assert(logger.errorCount() == 0);
    assert(ctx.dumpIR().find("ret double 0.000000e+00") != std::string::npos);

    // Statements after `return` in the same block are rejected as unreachable.
    std::vector<std::unique_ptr<viper::StatementAST>> badStmts;
    badStmts.push_back(std::make_unique<viper::ReturnStatementAST>(
        std::make_unique<viper::NumberExpressionAST>(1.0)));
    badStmts.push_back(std::make_unique<viper::ReturnStatementAST>(
        std::make_unique<viper::NumberExpressionAST>(2.0)));
    auto badFn = std::make_unique<viper::FunctionAST>(
        std::make_unique<viper::PrototypeAST>("unreachable_fn", std::vector<std::string>{}),
        std::make_unique<viper::BlockAST>(std::move(badStmts)));
    assert(badFn->codegen(ctx) == nullptr);
    assert(logger.errorCount() == 1);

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

void testTopLevelVariableDeclaration() {
    std::FILE* f = makeStringFile("var x = 10;\nx;\n");
    std::FILE* out = makeStringFile("");
    std::FILE* err = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, out, err);

    parser.mainLoop(false);
    assert(parser.errorCount() == 0);
    assert(parser.codegen().dumpIR().find(
        "@x = global double 1.000000e+01") != std::string::npos);

    std::string output = readStringFile(out);
    assert(output.find("Read variable declaration:") != std::string::npos);
    assert(output.find("load double, ptr @x") != std::string::npos);

    std::fclose(f);
    std::fclose(out);
    std::fclose(err);
}

void testParseAndCodegenErrors() {
    std::FILE* f = makeStringFile(
        "fn bad(x 123) { return x; }\n"
        "fn bad2(x,) { return x; }\n"
        "fn missingBrace(x) return x;\n"
        "fn missingSemi(x) { return x }\n"
        "(1 + 2;\n"
        "fn undefVar(x) { return y; }\n"
        "fn dup(x) { return x; }\n"
        "fn dup(x) { return x + 1; }\n"
        "fn afterRet(x) { return x; y = 1; }\n"
        "unknownFn(1);\n"
        "dup(1, 2);\n");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.mainLoop(false);
    assert(parser.errorCount() >= 10);

    std::fclose(f);
    std::fclose(devNull);
}

} // namespace

int main() {
    testLexerTokens();
    testParserPrecedenceAndAst();
    testCodegenExternAndFunction();
    testStatementsAndBlocks();
    testMultipleTopLevelExpressions();
    testTopLevelVariableDeclaration();
    testParseAndCodegenErrors();
    std::printf("All Viper tests passed.\n");
    return 0;
}
