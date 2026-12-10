#pragma once

#include <cstddef>
#include <cstdio>
#include <map>
#include <memory>
#include <string>

#include "viper/codegen/codegen_context.h"
#include "viper/utils/error_logger.h"

namespace viper {

class BlockAST;
class ExpressionAST;
class FunctionAST;
class Lexer;
class PrototypeAST;
class StatementAST;
class VariableDeclarationAST;
class ViperJIT;

/*
 * Recursive-descent and operator-precedence parser that drives Viper's REPL
 * and file compilation loop.
 */
class Parser {
public:
    explicit Parser(Lexer& lexer,
                    std::FILE* out = stderr,
                    std::FILE* errOut = stderr,
                    ViperJIT* jit = nullptr);
    ~Parser();

    int currentToken() const { return CurrentToken_; }
    int getNextToken();

    int getTokenPrecedence() const;
    void setOperatorPrecedence(int op, int precedence);

    std::unique_ptr<ExpressionAST> parseExpression();
    std::unique_ptr<StatementAST> parseStatement();
    std::unique_ptr<BlockAST> parseBlock();
    std::unique_ptr<PrototypeAST> parsePrototype();
    std::unique_ptr<FunctionAST> parseDefinition();
    std::unique_ptr<FunctionAST> parseTopLevelExpression();
    std::unique_ptr<PrototypeAST> parseExtern();

    /* Runs the top-level parse + LLVM IR codegen loop until token_eof. */
    void mainLoop(bool interactive = false);

    CodegenContext& codegen() { return codegen_; }
    const CodegenContext& codegen() const { return codegen_; }
    int errorCount() const { return logger_.errorCount(); }
    bool hasEvaluatedTopLevel() const { return hasEvaluatedTopLevel_; }
    bool hasDefinedFunction(const std::string& name) const;
    std::size_t definedFunctionArity(const std::string& name) const;

private:
    std::unique_ptr<ExpressionAST> parseNumberExpression();
    std::unique_ptr<ExpressionAST> parseStringExpression();
    std::unique_ptr<ExpressionAST> parseParentExpression();
    std::unique_ptr<ExpressionAST> parseIdentifierExpression();
    std::unique_ptr<ExpressionAST> parseIdentifierExpressionWithName(
        const std::string& Name);
    std::unique_ptr<ExpressionAST> parsePrimary();
    std::unique_ptr<ExpressionAST> parseUnary();
    std::unique_ptr<ExpressionAST> parseBinaryOperationsRHS(
        int ExpressionPrecedence, std::unique_ptr<ExpressionAST> LHS);
    std::unique_ptr<StatementAST> parseReturnStatement();
    std::unique_ptr<StatementAST> parseAssignmentStatement(bool requireSemicolon = true);
    std::unique_ptr<StatementAST> parseIfStatement();
    std::unique_ptr<StatementAST> parseWhileStatement();
    std::unique_ptr<StatementAST> parseDoWhileStatement();
    std::unique_ptr<StatementAST> parseForStatement();
    std::unique_ptr<VariableDeclarationAST> parseVariableDeclaration();

    /* Re-emits stored function declarations into codegen_.module() after reset. */
    void syncPrototypesToModule();

    /* Hands off codegen_'s Module/Context and re-populates declarations for JIT. */
    CodegenContext::CompiledModule takeAndResetModule();

    /*
     * Top-level handlers: parse each construct, emit its LLVM IR, and either
     * submit it to ViperJIT (when enabled) or print diagnostics to out_.
     */
    void handleDefinition();
    void handleExtern();
    void handleVariableDeclaration();
    void handleTopLevelExpression();

    Lexer& lexer_;
    ErrorLogger logger_;
    CodegenContext codegen_;
    std::FILE* out_;
    ViperJIT* jit_ = nullptr;
    int CurrentToken_ = 0; /* Current lookahead token; 0 means unprimed. */
    std::map<int, int> BinopPrecedence_;
    std::map<std::string, std::unique_ptr<PrototypeAST>> functionProtos_;
    std::map<std::string, std::size_t> definedFunctions_;
    bool hasEvaluatedTopLevel_ = false;
};

} // namespace viper
