#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

#include "viper/lexer/lexer.h"
#include "viper/lexer/token.h"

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

    std::FILE* fForDo = makeStringFile(
        "for (var i = 0; i < 10; i = i + 1) { do { i = i + 1; } while (i < 5); }\n");
    viper::Lexer forDoLexer(fForDo);
    assert(forDoLexer.getTok() == viper::token_for);
    assert(forDoLexer.getTok() == '(');
    assert(forDoLexer.getTok() == viper::token_var);
    assert(forDoLexer.getTok() == viper::token_identifier);
    assert(forDoLexer.identifier() == "i");
    assert(forDoLexer.getTok() == '=');
    assert(forDoLexer.getTok() == viper::token_number);
    assert(forDoLexer.getTok() == ';');
    assert(forDoLexer.getTok() == viper::token_identifier);
    assert(forDoLexer.getTok() == '<');
    assert(forDoLexer.getTok() == viper::token_number);
    assert(forDoLexer.getTok() == ';');
    assert(forDoLexer.getTok() == viper::token_identifier);
    assert(forDoLexer.getTok() == '=');
    assert(forDoLexer.getTok() == viper::token_identifier);
    assert(forDoLexer.getTok() == '+');
    assert(forDoLexer.getTok() == viper::token_number);
    assert(forDoLexer.getTok() == ')');
    assert(forDoLexer.getTok() == '{');
    assert(forDoLexer.getTok() == viper::token_do);
    assert(forDoLexer.getTok() == '{');
    assert(forDoLexer.getTok() == viper::token_identifier);
    assert(forDoLexer.getTok() == '=');
    assert(forDoLexer.getTok() == viper::token_identifier);
    assert(forDoLexer.getTok() == '+');
    assert(forDoLexer.getTok() == viper::token_number);
    assert(forDoLexer.getTok() == ';');
    assert(forDoLexer.getTok() == '}');
    assert(forDoLexer.getTok() == viper::token_while);
    assert(forDoLexer.getTok() == '(');
    assert(forDoLexer.getTok() == viper::token_identifier);
    assert(forDoLexer.getTok() == '<');
    assert(forDoLexer.getTok() == viper::token_number);
    assert(forDoLexer.getTok() == ')');
    assert(forDoLexer.getTok() == ';');
    assert(forDoLexer.getTok() == '}');
    assert(forDoLexer.getTok() == viper::token_eof);
    std::fclose(fForDo);
}

void testStringLiteral() {
    std::FILE* f = makeStringFile("\"hello\\n\\t\\r\\\\\\\"world\" \"\";\n");
    viper::Lexer lexer(f);
    assert(lexer.getTok() == viper::token_string);
    assert(lexer.stringValue() == "hello\n\t\r\\\"world");
    assert(lexer.getTok() == viper::token_string);
    assert(lexer.stringValue().empty());
    assert(lexer.getTok() == ';');
    assert(lexer.getTok() == viper::token_eof);
    std::fclose(f);

    std::FILE* fUnterm = makeStringFile("\"unterminated");
    viper::Lexer untermLexer(fUnterm);
    assert(untermLexer.getTok() == viper::token_error);
    assert(untermLexer.getTok() == viper::token_eof);
    std::fclose(fUnterm);

    std::FILE* fUntermEscape = makeStringFile("\"unterminated\\");
    viper::Lexer untermEscLexer(fUntermEscape);
    assert(untermEscLexer.getTok() == viper::token_error);
    assert(untermEscLexer.getTok() == viper::token_eof);
    std::fclose(fUntermEscape);
}

} // namespace

int main() {
    testLexerTokens();
    testStringLiteral();
    std::printf("All Viper lexer tests passed.\n");
    return 0;
}
