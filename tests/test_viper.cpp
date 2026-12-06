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

    std::FILE* fOps = makeStringFile(
        "if (a <= b && c >= d || !(e == f) && g != h) { return 1; } else { return 0; }\n");
    viper::Lexer opLexer(fOps);
    assert(opLexer.getTok() == viper::token_if);
    assert(opLexer.getTok() == '(');
    assert(opLexer.getTok() == viper::token_identifier);
    assert(opLexer.getTok() == viper::token_less_equal);
    assert(opLexer.getTok() == viper::token_identifier);
    assert(opLexer.getTok() == viper::token_logical_and);
    assert(opLexer.getTok() == viper::token_identifier);
    assert(opLexer.getTok() == viper::token_greater_equal);
    assert(opLexer.getTok() == viper::token_identifier);
    assert(opLexer.getTok() == viper::token_logical_or);
    assert(opLexer.getTok() == '!');
    assert(opLexer.getTok() == '(');
    assert(opLexer.getTok() == viper::token_identifier);
    assert(opLexer.getTok() == viper::token_equal);
    assert(opLexer.getTok() == viper::token_identifier);
    assert(opLexer.getTok() == ')');
    assert(opLexer.getTok() == viper::token_logical_and);
    assert(opLexer.getTok() == viper::token_identifier);
    assert(opLexer.getTok() == viper::token_not_equal);
    assert(opLexer.getTok() == viper::token_identifier);
    assert(opLexer.getTok() == ')');
    assert(opLexer.getTok() == '{');
    assert(opLexer.getTok() == viper::token_return);
    assert(opLexer.getTok() == viper::token_number);
    assert(opLexer.getTok() == ';');
    assert(opLexer.getTok() == '}');
    assert(opLexer.getTok() == viper::token_else);
    assert(opLexer.getTok() == '{');
    assert(opLexer.getTok() == viper::token_return);
    assert(opLexer.getTok() == viper::token_number);
    assert(opLexer.getTok() == ';');
    assert(opLexer.getTok() == '}');
    assert(opLexer.getTok() == viper::token_eof);
    std::fclose(fOps);

    std::FILE* fWhile = makeStringFile("while (x > 0) { x = x - 1; }\n");
    viper::Lexer whileLexer(fWhile);
    assert(whileLexer.getTok() == viper::token_while);
    assert(whileLexer.getTok() == '(');
    assert(whileLexer.getTok() == viper::token_identifier);
    assert(whileLexer.getTok() == '>');
    assert(whileLexer.getTok() == viper::token_number);
    assert(whileLexer.getTok() == ')');
    assert(whileLexer.getTok() == '{');
    assert(whileLexer.getTok() == viper::token_identifier);
    assert(whileLexer.getTok() == '=');
    assert(whileLexer.getTok() == viper::token_identifier);
    assert(whileLexer.getTok() == '-');
    assert(whileLexer.getTok() == viper::token_number);
    assert(whileLexer.getTok() == ';');
    assert(whileLexer.getTok() == '}');
    assert(whileLexer.getTok() == viper::token_eof);
    std::fclose(fWhile);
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

void testLogicalAndComparisonOperators() {
    std::FILE* devNull = makeStringFile("");

    // Verify precedence: ! > arithmetic > relational > equality > && > ||
    std::FILE* fPrec = makeStringFile("!a && b + 1 <= c * 2 || d == e && f != g");
    viper::Lexer lexPrec(fPrec);
    viper::Parser parserPrec(lexPrec, devNull, devNull);
    parserPrec.getNextToken();
    auto fn = parserPrec.parseTopLevelExpression();
    assert(fn != nullptr);
    assert(parserPrec.errorCount() == 0);

    auto* retStmt = dynamic_cast<const viper::ReturnStatementAST*>(
        fn->getBodyConst()->getStatements()[0].get());
    assert(retStmt != nullptr);
    auto* rootOr = dynamic_cast<const viper::LogicalExpressionAST*>(retStmt->getValueConst());
    assert(rootOr != nullptr);
    assert(rootOr->getOp() == viper::token_logical_or);

    auto* leftAnd = dynamic_cast<const viper::LogicalExpressionAST*>(rootOr->getLHSRaw());
    assert(leftAnd != nullptr);
    assert(leftAnd->getOp() == viper::token_logical_and);
    auto* notA = dynamic_cast<const viper::UnaryExpressionAST*>(leftAnd->getLHSRaw());
    assert(notA != nullptr);
    assert(notA->getOp() == '!');
    auto* leExpr = dynamic_cast<const viper::BinaryExpressionAST*>(leftAnd->getRHSRaw());
    assert(leExpr != nullptr);
    assert(leExpr->getOp() == viper::token_less_equal);

    auto* rightAnd = dynamic_cast<const viper::LogicalExpressionAST*>(rootOr->getRHSRaw());
    assert(rightAnd != nullptr);
    assert(rightAnd->getOp() == viper::token_logical_and);
    auto* eqExpr = dynamic_cast<const viper::BinaryExpressionAST*>(rightAnd->getLHSRaw());
    assert(eqExpr != nullptr);
    assert(eqExpr->getOp() == viper::token_equal);
    auto* neqExpr = dynamic_cast<const viper::BinaryExpressionAST*>(rightAnd->getRHSRaw());
    assert(neqExpr != nullptr);
    assert(neqExpr->getOp() == viper::token_not_equal);

    std::fclose(fPrec);

    // Verify IR generation for comparisons, short-circuiting && / ||, !, %, and global const eval.
    std::FILE* fIR = makeStringFile(
        "var g_and = 1 && 0;\n"
        "var g_or = 0 || 5;\n"
        "var g_not = !0;\n"
        "var g_cmp = 5 >= 5 && 4 != 3;\n"
        "extern ping(x);\n"
        "fn logic(a, b, c) {\n"
        "    var m = a % 2;\n"
        "    var cmp = (a > b) + (a <= b) + (b >= c) + (a == c) + (b != c);\n"
        "    if (a > 0 && ping(b)) {\n"
        "        return 1;\n"
        "    }\n"
        "    if (a == 0 || !c) {\n"
        "        return cmp + m;\n"
        "    }\n"
        "    return 0;\n"
        "}\n");
    viper::Lexer lexIR(fIR);
    viper::Parser parserIR(lexIR, devNull, devNull);
    parserIR.mainLoop(false);
    assert(parserIR.errorCount() == 0);

    std::string ir = parserIR.codegen().dumpIR();
    assert(ir.find("@g_and = global double 0.000000e+00") != std::string::npos);
    assert(ir.find("@g_or = global double 1.000000e+00") != std::string::npos);
    assert(ir.find("@g_not = global double 1.000000e+00") != std::string::npos);
    assert(ir.find("@g_cmp = global double 1.000000e+00") != std::string::npos);
    assert(ir.find("frem double") != std::string::npos);
    assert(ir.find("fcmp ogt double") != std::string::npos);
    assert(ir.find("fcmp ole double") != std::string::npos);
    assert(ir.find("fcmp oge double") != std::string::npos);
    assert(ir.find("fcmp oeq double") != std::string::npos);
    assert(ir.find("fcmp one double") != std::string::npos);
    assert(ir.find("and.rhs") != std::string::npos);
    assert(ir.find("and.end") != std::string::npos);
    assert(ir.find("or.rhs") != std::string::npos);
    assert(ir.find("or.end") != std::string::npos);
    assert(ir.find("phi double") != std::string::npos);

    std::fclose(fIR);
    std::fclose(devNull);
}

void testIfElseIfElse() {
    std::FILE* devNull = makeStringFile("");
    std::FILE* f = makeStringFile(
        "fn classify(x) {\n"
        "    if (x < 0) {\n"
        "        return 0 - 1;\n"
        "    } else if (x == 0) {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "fn clamp(x, lo, hi) {\n"
        "    var res = x;\n"
        "    if (x < lo) {\n"
        "        var tmp = lo;\n"
        "        res = tmp;\n"
        "    } else if (x > hi) {\n"
        "        var tmp = hi;\n"
        "        res = tmp;\n"
        "    }\n"
        "    return res;\n"
        "}\n"
        "fn singleStmt(a, b) {\n"
        "    if (a > 0 && b > 0)\n"
        "        return a + b;\n"
        "    else if (a > 0)\n"
        "        return a;\n"
        "    else\n"
        "        return 0;\n"
        "}\n"
        "fn onlyIf(x) {\n"
        "    var res = 1;\n"
        "    if (x > 10) {\n"
        "        res = 2;\n"
        "    }\n"
        "    return res;\n"
        "}\n");

    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);
    parser.mainLoop(false);
    assert(parser.errorCount() == 0);

    std::string ir = parser.codegen().dumpIR();
    assert(ir.find("define double @classify(double %x)") != std::string::npos);
    assert(ir.find("br i1 %ifcond, label %if.then, label %if.else") != std::string::npos);
    assert(ir.find("define double @clamp(double %x, double %lo, double %hi)") != std::string::npos);
    assert(ir.find("if.end:") != std::string::npos);
    assert(ir.find("define double @singleStmt(double %a, double %b)") != std::string::npos);
    assert(ir.find("define double @onlyIf(double %x)") != std::string::npos);

    std::fclose(f);
    std::fclose(devNull);
}

void testWhileLoop() {
    std::FILE* devNull = makeStringFile("");
    std::FILE* f = makeStringFile(
        "fn sumTo(n) {\n"
        "    var i = 1;\n"
        "    var total = 0;\n"
        "    while (i <= n) {\n"
        "        var step = i;\n"
        "        total = total + step;\n"
        "        i = i + 1;\n"
        "    }\n"
        "    return total;\n"
        "}\n"
        "fn countdown(x) {\n"
        "    while (x > 0)\n"
        "        x = x - 1;\n"
        "    return x;\n"
        "}\n"
        "fn logicWhile(a, b) {\n"
        "    while (a > 0 && b > 0) {\n"
        "        a = a - 1;\n"
        "        b = b - 1;\n"
        "    }\n"
        "    return a + b;\n"
        "}\n"
        "fn nestedWhileAndIf(n) {\n"
        "    var i = 0;\n"
        "    var acc = 0;\n"
        "    while (i < n) {\n"
        "        var j = 0;\n"
        "        while (j < i) {\n"
        "            if (j % 2 == 0) {\n"
        "                acc = acc + j;\n"
        "            }\n"
        "            j = j + 1;\n"
        "        }\n"
        "        i = i + 1;\n"
        "    }\n"
        "    return acc;\n"
        "}\n"
        "fn earlyReturnInWhile(x) {\n"
        "    while (x > 0) {\n"
        "        return x;\n"
        "    }\n"
        "    return 0;\n"
        "}\n"
        "fn sequentialScopedVars(n) {\n"
        "    var i = 0;\n"
        "    while (i < n) {\n"
        "        var tmp = i * 2;\n"
        "        i = i + 1;\n"
        "    }\n"
        "    var tmp = i;\n"
        "    return tmp;\n"
        "}\n");

    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);
    parser.mainLoop(false);
    assert(parser.errorCount() == 0);

    std::string ir = parser.codegen().dumpIR();
    assert(ir.find("define double @sumTo(double %n)") != std::string::npos);
    assert(ir.find("br label %while.cond") != std::string::npos);
    assert(ir.find("br i1 %whilecond, label %while.body, label %while.end") != std::string::npos);
    assert(ir.find("define double @countdown(double %x)") != std::string::npos);
    assert(ir.find("define double @logicWhile(double %a, double %b)") != std::string::npos);
    assert(ir.find("and.rhs") != std::string::npos);
    assert(ir.find("define double @nestedWhileAndIf(double %n)") != std::string::npos);
    assert(ir.find("define double @earlyReturnInWhile(double %x)") != std::string::npos);
    assert(ir.find("define double @sequentialScopedVars(double %n)") != std::string::npos);

    std::fclose(f);
    std::fclose(devNull);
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
        "fn badIf(x) { if x > 0 { return 1; } }\n"
        "fn badIfParen(x) { if (x > 0 { return 1; } }\n"
        "fn strayElse(x) { else { return 1; } }\n"
        "fn afterAllRet(x) { if (x > 0) { return 1; } else { return 2; } return 3; }\n"
        "fn badWhile(x) { while x > 0 { return 1; } }\n"
        "fn badWhileParen(x) { while (x > 0 { return 1; } }\n"
        "fn badWhileBody(x) { while (x > 0) }\n"
        "fn badWhileCond(x) { while (missing > 0) { return 1; } }\n"
        "unknownFn(1);\n"
        "dup(1, 2);\n");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.mainLoop(false);
    assert(parser.errorCount() >= 18);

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
    testLogicalAndComparisonOperators();
    testIfElseIfElse();
    testWhileLoop();
    testParseAndCodegenErrors();
    std::printf("All Viper tests passed.\n");
    return 0;
}
