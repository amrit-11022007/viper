#include <cassert>
#include <cstdio>
#include <string>

#include "viper/ast/expressions.h"
#include "viper/ast/function.h"
#include "viper/ast/prototype.h"
#include "viper/ast/statements.h"
#include "viper/lexer/lexer.h"
#include "viper/lexer/token.h"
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

    std::fclose(f);
    std::fclose(devNull);
}

void testLogicalAndComparisonPrecedence() {
    std::FILE* devNull = makeStringFile("");

    /* Verify precedence: ! > arithmetic > relational > equality > && > || */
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
    std::fclose(devNull);
}

void testForAndDoWhileParsing() {
    std::FILE* devNull = makeStringFile("");
    std::FILE* f = makeStringFile(
        "fn loops(n) {\n"
        "    var total = 0;\n"
        "    for (var i = 0; i < n; i = i + 1) {\n"
        "        total = total + i;\n"
        "    }\n"
        "    var j = 0;\n"
        "    for (j = 0; j < n; j = j + 1)\n"
        "        total = total + j;\n"
        "    for (; j > 0; j = j - 1) {\n"
        "        total = total + 1;\n"
        "    }\n"
        "    do {\n"
        "        total = total - 1;\n"
        "    } while (total > 0);\n"
        "    do total = total + 1; while (total < 3);\n"
        "    return total;\n"
        "}\n");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);
    parser.getNextToken();
    auto fn = parser.parseDefinition();
    assert(fn != nullptr);
    assert(parser.errorCount() == 0);

    const viper::BlockAST* body = fn->getBodyConst();
    assert(body != nullptr);
    assert(body->getStatements().size() == 8);

    auto* forWithVar = dynamic_cast<const viper::ForStatementAST*>(
        body->getStatements()[1].get());
    assert(forWithVar != nullptr);
    assert(dynamic_cast<const viper::VariableDeclarationAST*>(forWithVar->getInitConst()) != nullptr);
    assert(forWithVar->getConditionConst() != nullptr);
    assert(dynamic_cast<const viper::AssignmentStatementAST*>(forWithVar->getStepConst()) != nullptr);

    auto* forWithAssign = dynamic_cast<const viper::ForStatementAST*>(
        body->getStatements()[3].get());
    assert(forWithAssign != nullptr);
    assert(dynamic_cast<const viper::AssignmentStatementAST*>(forWithAssign->getInitConst()) != nullptr);

    auto* forNoInit = dynamic_cast<const viper::ForStatementAST*>(
        body->getStatements()[4].get());
    assert(forNoInit != nullptr);
    assert(forNoInit->getInitConst() == nullptr);

    auto* doBlock = dynamic_cast<const viper::DoWhileStatementAST*>(
        body->getStatements()[5].get());
    assert(doBlock != nullptr);
    assert(doBlock->getBodyConst() != nullptr);
    assert(doBlock->getConditionConst() != nullptr);

    auto* doSingle = dynamic_cast<const viper::DoWhileStatementAST*>(
        body->getStatements()[6].get());
    assert(doSingle != nullptr);

    std::fclose(f);
    std::fclose(devNull);
}

void testStringLiteralParsing() {
    std::FILE* devNull = makeStringFile("");
    std::FILE* f = makeStringFile(
        "var g = \"hello\";\n"
        "fn useStr() {\n"
        "    var s = \"world\";\n"
        "    s = \"updated\";\n"
        "    return 1;\n"
        "}\n");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);
    parser.mainLoop(false);
    assert(parser.errorCount() == 0);
    std::fclose(f);

    std::FILE* fBad = makeStringFile("var broken = \"unterminated");
    viper::Lexer badLexer(fBad);
    viper::Parser badParser(badLexer, devNull, devNull);
    badParser.mainLoop(false);
    assert(badParser.errorCount() >= 1);
    std::fclose(fBad);
    std::fclose(devNull);
}

void testParserErrors() {
    std::FILE* f = makeStringFile(
        "fn bad(x 123) { return x; }\n"
        "fn bad2(x,) { return x; }\n"
        "fn missingBrace(x) return x;\n"
        "fn missingSemi(x) { return x }\n"
        "(1 + 2;\n"
        "fn badIf(x) { if x > 0 { return 1; } }\n"
        "fn badIfParen(x) { if (x > 0 { return 1; } }\n"
        "fn strayElse(x) { else { return 1; } }\n"
        "fn badWhile(x) { while x > 0 { return 1; } }\n"
        "fn badWhileParen(x) { while (x > 0 { return 1; } }\n"
        "fn badWhileBody(x) { while (x > 0) }\n"
        "fn badForParen(x) { for x = 0; x < 5; x = x + 1 { return 1; } }\n"
        "fn badForInitSemi(x) { for (var i = 0 i < 5; i = i + 1) { return 1; } }\n"
        "fn badForCondSemi(x) { for (var i = 0; i < 5 i = i + 1) { return 1; } }\n"
        "fn badForStep(x) { for (var i = 0; i < 5; i + 1) { return 1; } }\n"
        "fn badForCloseParen(x) { for (var i = 0; i < 5; i = i + 1 { return 1; } }\n"
        "fn badDoNoWhile(x) { do { x = x - 1; } (x > 0); }\n"
        "fn badDoParen(x) { do { x = x - 1; } while x > 0; }\n"
        "fn badDoSemi(x) { do { x = x - 1; } while (x > 0) }\n");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.mainLoop(false);
    assert(parser.errorCount() >= 19);

    std::fclose(f);
    std::fclose(devNull);
}

} // namespace

int main() {
    testParserPrecedenceAndAst();
    testLogicalAndComparisonPrecedence();
    testForAndDoWhileParsing();
    testStringLiteralParsing();
    testParserErrors();
    std::printf("All Viper parser tests passed.\n");
    return 0;
}
