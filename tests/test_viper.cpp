#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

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
        ".5 + foo_bar\n");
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
    assert(lexer.getTok() == viper::token_eof);

    std::fclose(f);
}

void testParserPrecedenceAndAst() {
    std::FILE* f = makeStringFile("1 + 2 * 3 - 4");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.getNextToken();
    auto fn = parser.parseTopLevelExpression();
    assert(fn != nullptr);
    assert(parser.errorCount() == 0);
    assert(fn->getProto()->getName() == "__anon_expr");

    // ((1 + (2 * 3)) - 4)
    auto* root = dynamic_cast<const viper::BinaryExpressionAST*>(fn->getBodyConst());
    assert(root != nullptr);
    assert(root->getOp() == '-');

    auto* rhsNum = dynamic_cast<const viper::NumberExpressionAST*>(root->getRHSRaw());
    assert(rhsNum != nullptr);
    assert(std::fabs(rhsNum->getVal() - 4.0) < 1e-9);

    auto* add = dynamic_cast<const viper::BinaryExpressionAST*>(root->getLHSRaw());
    assert(add != nullptr);
    assert(add->getOp() == '+');

    auto* lhsOne = dynamic_cast<const viper::NumberExpressionAST*>(add->getLHSRaw());
    assert(lhsOne != nullptr);
    assert(std::fabs(lhsOne->getVal() - 1.0) < 1e-9);

    auto* mul = dynamic_cast<const viper::BinaryExpressionAST*>(add->getRHSRaw());
    assert(mul != nullptr);
    assert(mul->getOp() == '*');

    std::fclose(f);
    std::fclose(devNull);
}

void testParserFunctionAndCall() {
    std::FILE* f = makeStringFile(
        "extern cos(x);\n"
        "function add(a b) a + cos(b);\n");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.getNextToken();
    auto ext = parser.parseExtern();
    assert(ext != nullptr);
    assert(ext->getName() == "cos");
    assert(ext->getArgs().size() == 1);
    assert(ext->getArgs()[0] == "x");
    assert(parser.currentToken() == ';');

    parser.getNextToken();
    assert(parser.currentToken() == viper::token_function);
    auto fn = parser.parseDefinition();
    assert(fn != nullptr);
    assert(fn->getProto()->getName() == "add");
    assert(fn->getProto()->getArgs().size() == 2);
    assert(fn->getProto()->getArgs()[0] == "a");
    assert(fn->getProto()->getArgs()[1] == "b");

    auto* body = dynamic_cast<const viper::BinaryExpressionAST*>(fn->getBodyConst());
    assert(body != nullptr);
    assert(body->getOp() == '+');

    auto* call = dynamic_cast<const viper::CallExpressionAST*>(body->getRHSRaw());
    assert(call != nullptr);
    assert(call->getCallee() == "cos");
    assert(call->getArgs().size() == 1);

    assert(parser.errorCount() == 0);
    std::fclose(f);
    std::fclose(devNull);
}

void testParserErrors() {
    std::FILE* f = makeStringFile("function bad(x 123) x;\n(1 + 2\n");
    std::FILE* devNull = makeStringFile("");
    viper::Lexer lexer(f);
    viper::Parser parser(lexer, devNull, devNull);

    parser.mainLoop(false);
    assert(parser.errorCount() >= 2);

    std::fclose(f);
    std::fclose(devNull);
}

} // namespace

int main() {
    testLexerTokens();
    testParserPrecedenceAndAst();
    testParserFunctionAndCall();
    testParserErrors();
    std::printf("All Viper tests passed.\n");
    return 0;
}
