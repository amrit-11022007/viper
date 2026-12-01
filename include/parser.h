#pragma once

#include <cstdio>
#include <map>
#include <memory>
#include "ast.h"
#include "lexer.h"
#include "utils.h"

namespace viper {

class Parser {
public:
    explicit Parser(Lexer& lexer,
                    std::FILE* out = stderr,
                    std::FILE* errOut = stderr);

    int currentToken() const { return CurrentToken_; }
    int getNextToken();

    int getTokenPrecedence() const;
    void setOperatorPrecedence(char op, int precedence);

    std::unique_ptr<ExpressionAST> parseExpression();
    std::unique_ptr<PrototypeAST> parsePrototype();
    std::unique_ptr<FunctionAST> parseDefinition();
    std::unique_ptr<FunctionAST> parseTopLevelExpression();
    std::unique_ptr<PrototypeAST> parseExtern();

    void mainLoop(bool interactive = false);

    int errorCount() const { return logger_.errorCount(); }

private:
    std::unique_ptr<ExpressionAST> parseNumberExpression();
    std::unique_ptr<ExpressionAST> parseParentExpression();
    std::unique_ptr<ExpressionAST> parseIdentifierExpression();
    std::unique_ptr<ExpressionAST> parsePrimary();
    std::unique_ptr<ExpressionAST> parseBinaryOperationsRHS(
        int ExpressionPrecedence, std::unique_ptr<ExpressionAST> LHS);

    void handleDefinition();
    void handleExtern();
    void handleTopLevelExpression();

    Lexer& lexer_;
    ErrorLogger logger_;
    std::FILE* out_;
    int CurrentToken_ = 0;
    std::map<char, int> BinopPrecedence_;
};

} // namespace viper
