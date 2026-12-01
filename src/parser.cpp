#include "parser.h"
#include <string>
#include <vector>

namespace viper {

Parser::Parser(Lexer& lexer, std::FILE* out, std::FILE* errOut)
    : lexer_(lexer),
      logger_(errOut),
      out_(out),
      BinopPrecedence_{
          {'<', 10},
          {'+', 20},
          {'-', 20},
          {'*', 40},
      } {}

int Parser::getNextToken() {
    CurrentToken_ = lexer_.getTok();
    return CurrentToken_;
}

int Parser::getTokenPrecedence() const {
    if (CurrentToken_ < 0 || CurrentToken_ > 127) {
        return -1;
    }

    auto it = BinopPrecedence_.find(static_cast<char>(CurrentToken_));
    if (it == BinopPrecedence_.end() || it->second <= 0) {
        return -1;
    }
    return it->second;
}

void Parser::setOperatorPrecedence(char op, int precedence) {
    BinopPrecedence_[op] = precedence;
}

std::unique_ptr<ExpressionAST> Parser::parseNumberExpression() {
    auto Result = std::make_unique<NumberExpressionAST>(lexer_.number());
    getNextToken();
    return Result;
}

std::unique_ptr<ExpressionAST> Parser::parseParentExpression() {
    getNextToken(); // eat '('
    auto V = parseExpression();
    if (!V) {
        return nullptr;
    }

    if (CurrentToken_ != ')') {
        return logger_.logError("expected ')'");
    }
    getNextToken(); // eat ')'
    return V;
}

std::unique_ptr<ExpressionAST> Parser::parseIdentifierExpression() {
    std::string IdName = lexer_.identifier();
    getNextToken(); // eat identifier

    if (CurrentToken_ != '(') {
        return std::make_unique<VariableExpressionAST>(IdName);
    }

    getNextToken(); // eat '('
    std::vector<std::unique_ptr<ExpressionAST>> Args;
    if (CurrentToken_ != ')') {
        while (true) {
            if (auto Arg = parseExpression()) {
                Args.push_back(std::move(Arg));
            } else {
                return nullptr;
            }

            if (CurrentToken_ == ')') {
                break;
            }

            if (CurrentToken_ != ',') {
                return logger_.logError("Expected ')' or ',' in argument list");
            }
            getNextToken();
        }
    }

    getNextToken(); // eat ')'
    return std::make_unique<CallExpressionAST>(IdName, std::move(Args));
}

std::unique_ptr<ExpressionAST> Parser::parsePrimary() {
    switch (CurrentToken_) {
        case token_identifier:
            return parseIdentifierExpression();
        case token_number:
            return parseNumberExpression();
        case '(':
            return parseParentExpression();
        default:
            return logger_.logError("unknown token when expecting an expression");
    }
}

std::unique_ptr<ExpressionAST> Parser::parseExpression() {
    auto LHS = parsePrimary();
    if (!LHS) {
        return nullptr;
    }
    return parseBinaryOperationsRHS(0, std::move(LHS));
}

std::unique_ptr<ExpressionAST> Parser::parseBinaryOperationsRHS(
    int ExpressionPrecedence, std::unique_ptr<ExpressionAST> LHS) {
    while (true) {
        int TokenPrecedence = getTokenPrecedence();
        if (TokenPrecedence < ExpressionPrecedence) {
            return LHS;
        }

        int BinOp = CurrentToken_;
        getNextToken(); // eat binary operator

        auto RHS = parsePrimary();
        if (!RHS) {
            return nullptr;
        }

        int NextPrec = getTokenPrecedence();
        if (TokenPrecedence < NextPrec) {
            RHS = parseBinaryOperationsRHS(TokenPrecedence + 1, std::move(RHS));
            if (!RHS) {
                return nullptr;
            }
        }

        LHS = std::make_unique<BinaryExpressionAST>(
            static_cast<char>(BinOp), std::move(LHS), std::move(RHS));
    }
}

std::unique_ptr<PrototypeAST> Parser::parsePrototype() {
    if (CurrentToken_ != token_identifier) {
        return logger_.logErrorP("Expected function name in prototype");
    }

    std::string FnName = lexer_.identifier();
    getNextToken();

    if (CurrentToken_ != '(') {
        return logger_.logErrorP("Expected '(' in prototype");
    }

    std::vector<std::string> ArgNames;
    while (getNextToken() == token_identifier) {
        ArgNames.push_back(lexer_.identifier());
    }

    if (CurrentToken_ != ')') {
        return logger_.logErrorP("Expected ')' in prototype");
    }

    getNextToken(); // eat ')'
    return std::make_unique<PrototypeAST>(FnName, std::move(ArgNames));
}

std::unique_ptr<FunctionAST> Parser::parseDefinition() {
    getNextToken(); // eat 'function'
    auto Proto = parsePrototype();
    if (!Proto) {
        return nullptr;
    }

    if (auto E = parseExpression()) {
        return std::make_unique<FunctionAST>(std::move(Proto), std::move(E));
    }
    return nullptr;
}

std::unique_ptr<FunctionAST> Parser::parseTopLevelExpression() {
    if (auto E = parseExpression()) {
        auto Proto = std::make_unique<PrototypeAST>(
            "__anon_expr", std::vector<std::string>());
        return std::make_unique<FunctionAST>(std::move(Proto), std::move(E));
    }
    return nullptr;
}

std::unique_ptr<PrototypeAST> Parser::parseExtern() {
    getNextToken(); // eat 'extern'
    return parsePrototype();
}

void Parser::handleDefinition() {
    if (parseDefinition()) {
        std::fprintf(out_, "Parsed a function definition.\n");
    } else {
        getNextToken();
    }
}

void Parser::handleExtern() {
    if (parseExtern()) {
        std::fprintf(out_, "Parsed an extern\n");
    } else {
        getNextToken();
    }
}

void Parser::handleTopLevelExpression() {
    if (parseTopLevelExpression()) {
        std::fprintf(out_, "Parsed a top-level expression\n");
    } else {
        getNextToken();
    }
}

void Parser::mainLoop(bool interactive) {
    if (CurrentToken_ == 0) {
        if (interactive) {
            std::fprintf(out_, "ready> ");
            std::fflush(out_);
        }
        getNextToken();
    }

    while (true) {
        switch (CurrentToken_) {
            case token_eof:
                return;
            case ';':
                if (interactive) {
                    std::fprintf(out_, "ready> ");
                    std::fflush(out_);
                }
                getNextToken();
                break;
            case token_function:
                handleDefinition();
                break;
            case token_extern:
                handleExtern();
                break;
            default:
                handleTopLevelExpression();
                break;
        }
    }
}

} // namespace viper
