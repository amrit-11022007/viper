#include "viper/parser/parser.h"

#include <string>
#include <utility>
#include <vector>

#include <llvm/IR/Function.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/raw_ostream.h>

#include "viper/ast/expressions.h"
#include "viper/ast/function.h"
#include "viper/ast/prototype.h"
#include "viper/ast/statements.h"
#include "viper/jit/jit.h"
#include "viper/lexer/lexer.h"
#include "viper/lexer/token.h"

namespace viper {

namespace {

/*
 * Wraps a single top-level expression in a `return` statement inside a
 * BlockAST body so anonymous expressions compile uniformly as functions.
 */
std::unique_ptr<BlockAST> wrapExpressionAsBlock(std::unique_ptr<ExpressionAST> Expr) {
    std::vector<std::unique_ptr<StatementAST>> Statements;
    Statements.push_back(std::make_unique<ReturnStatementAST>(std::move(Expr)));
    return std::make_unique<BlockAST>(std::move(Statements));
}

} // namespace

Parser::Parser(Lexer& lexer, std::FILE* out, std::FILE* errOut, ViperJIT* jit)
    : lexer_(lexer),
      logger_(errOut),
      codegen_(logger_),
      out_(out),
      jit_(jit),
      BinopPrecedence_{
          {token_logical_or, 4},
          {token_logical_and, 6},
          {token_equal, 8},
          {token_not_equal, 8},
          {'<', 10},
          {'>', 10},
          {token_less_equal, 10},
          {token_greater_equal, 10},
          {'+', 20},
          {'-', 20},
          {'*', 40},
          {'/', 40},
          {'%', 40},
      } {}

Parser::~Parser() = default;

int Parser::getNextToken() {
    CurrentToken_ = lexer_.getTok();
    return CurrentToken_;
}

int Parser::getTokenPrecedence() const {
    auto it = BinopPrecedence_.find(CurrentToken_);
    if (it == BinopPrecedence_.end() || it->second <= 0) {
        return -1;
    }
    return it->second;
}

void Parser::setOperatorPrecedence(int op, int precedence) {
    BinopPrecedence_[op] = precedence;
}

std::unique_ptr<ExpressionAST> Parser::parseNumberExpression() {
    auto Result = std::make_unique<NumberExpressionAST>(lexer_.number());
    getNextToken();
    return Result;
}

std::unique_ptr<ExpressionAST> Parser::parseStringExpression() {
    auto Result = std::make_unique<StringExpressionAST>(lexer_.stringValue());
    getNextToken();
    return Result;
}

std::unique_ptr<ExpressionAST> Parser::parseParentExpression() {
    getNextToken(); /* eat '(' */
    auto V = parseExpression();
    if (!V) {
        return nullptr;
    }

    if (CurrentToken_ != ')') {
        return logger_.logError("expected ')'");
    }
    getNextToken(); /* eat ')' */
    return V;
}

std::unique_ptr<ExpressionAST> Parser::parseIdentifierExpression() {
    std::string IdName = lexer_.identifier();
    getNextToken();
    return parseIdentifierExpressionWithName(IdName);
}

std::unique_ptr<ExpressionAST> Parser::parseIdentifierExpressionWithName(
    const std::string& IdName
) {

    /* No '(' after identifier => variable reference; otherwise function call. */
    if (CurrentToken_ != '(') {
        return std::make_unique<VariableExpressionAST>(IdName);
    }

    getNextToken(); /* eat '(' */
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

    getNextToken(); /* eat ')' */
    return std::make_unique<CallExpressionAST>(IdName, std::move(Args));
}

std::unique_ptr<ExpressionAST> Parser::parsePrimary() {
    switch (CurrentToken_) {
        case token_identifier:
            return parseIdentifierExpression();
        case token_number:
            return parseNumberExpression();
        case token_string:
            return parseStringExpression();
        case '(':
            return parseParentExpression();
        case token_error:
            return logger_.logError("unterminated string literal");
        default:
            return logger_.logError("unknown token when expecting an expression");
    }
}

std::unique_ptr<ExpressionAST> Parser::parseUnary() {
    if (CurrentToken_ == '!') {
        int Op = CurrentToken_;
        getNextToken(); /* eat '!' */
        auto Operand = parseUnary();
        if (!Operand) {
            return nullptr;
        }
        return std::make_unique<UnaryExpressionAST>(Op, std::move(Operand));
    }
    return parsePrimary();
}

std::unique_ptr<ExpressionAST> Parser::parseExpression() {
    auto LHS = parseUnary();
    if (!LHS) {
        return nullptr;
    }
    return parseBinaryOperationsRHS(0, std::move(LHS));
}

/*
 * Operator-precedence climbing: folds binary operators whose precedence is at
 * least ExpressionPrecedence, delegating tighter operators to recursive calls
 * before building the parent AST node.
 */
std::unique_ptr<ExpressionAST> Parser::parseBinaryOperationsRHS(
    int ExpressionPrecedence, std::unique_ptr<ExpressionAST> LHS) {
    while (true) {
        int TokenPrecedence = getTokenPrecedence();
        if (TokenPrecedence < ExpressionPrecedence) {
            return LHS;
        }

        int BinOp = CurrentToken_;
        getNextToken();

        auto RHS = parseUnary();
        if (!RHS) {
            return nullptr;
        }

        /* If the next operator binds tighter, let it claim RHS as its LHS first. */
        int NextPrec = getTokenPrecedence();
        if (TokenPrecedence < NextPrec) {
            RHS = parseBinaryOperationsRHS(TokenPrecedence + 1, std::move(RHS));
            if (!RHS) {
                return nullptr;
            }
        }

        if (BinOp == token_logical_and || BinOp == token_logical_or) {
            LHS = std::make_unique<LogicalExpressionAST>(
                BinOp, std::move(LHS), std::move(RHS));
        } else {
            LHS = std::make_unique<BinaryExpressionAST>(
                BinOp, std::move(LHS), std::move(RHS));
        }
    }
}

std::unique_ptr<StatementAST> Parser::parseReturnStatement() {
    getNextToken(); /* eat 'return' */
    auto Expr = parseExpression();
    if (!Expr) {
        return nullptr;
    }

    if (CurrentToken_ != ';') {
        return logger_.logErrorS("Expected ';' after return statement");
    }
    getNextToken(); /* eat ';' */
    return std::make_unique<ReturnStatementAST>(std::move(Expr));
}

std::unique_ptr<StatementAST> Parser::parseAssignmentStatement(bool requireSemicolon) {
    if (CurrentToken_ != token_identifier) {
        return logger_.logErrorS("Expected identifier in assignment statement");
    }
    std::string Name = lexer_.identifier();
    getNextToken(); /* eat variable name */

    if (CurrentToken_ != '=') {
        return logger_.logErrorS("Expected '=' in assignment statement");
    }
    getNextToken(); /* eat '=' */

    auto Value = parseExpression();
    if (!Value) {
        return nullptr;
    }

    if (requireSemicolon) {
        if (CurrentToken_ != ';') {
            return logger_.logErrorS("Expected ';' after assignment statement");
        }
        getNextToken(); /* eat ';' */
    }
    return std::make_unique<AssignmentStatementAST>(std::move(Name), std::move(Value));
}

std::unique_ptr<VariableDeclarationAST> Parser::parseVariableDeclaration() {
    if (CurrentToken_ != token_var) {
        logger_.reportError("Expected 'var' in variable declaration");
        return nullptr;
    }
    getNextToken(); /* eat 'var' */

    if (CurrentToken_ != token_identifier) {
        logger_.reportError("Expected variable name after 'var'");
        return nullptr;
    }
    std::string Name = lexer_.identifier();
    getNextToken(); /* eat variable name */

    if (CurrentToken_ != '=') {
        logger_.reportError("Expected '=' in variable declaration");
        return nullptr;
    }
    getNextToken(); /* eat '=' */

    auto Initializer = parseExpression();
    if (!Initializer) {
        return nullptr;
    }
    return std::make_unique<VariableDeclarationAST>(std::move(Name), std::move(Initializer));
}

std::unique_ptr<StatementAST> Parser::parseIfStatement() {
    getNextToken(); /* eat 'if' */

    if (CurrentToken_ != '(') {
        return logger_.logErrorS("Expected '(' after 'if'");
    }
    getNextToken(); /* eat '(' */

    auto Condition = parseExpression();
    if (!Condition) {
        return nullptr;
    }

    if (CurrentToken_ != ')') {
        return logger_.logErrorS("Expected ')' after if condition");
    }
    getNextToken(); /* eat ')' */

    auto Then = parseStatement();
    if (!Then) {
        return nullptr;
    }

    std::unique_ptr<StatementAST> Else;
    if (CurrentToken_ == token_else) {
        getNextToken(); /* eat 'else' */
        Else = parseStatement();
        if (!Else) {
            return nullptr;
        }
    }

    return std::make_unique<IfStatementAST>(
        std::move(Condition), std::move(Then), std::move(Else));
}

std::unique_ptr<StatementAST> Parser::parseWhileStatement() {
    getNextToken(); /* eat 'while' */

    if (CurrentToken_ != '(') {
        return logger_.logErrorS("Expected '(' after 'while'");
    }
    getNextToken(); /* eat '(' */

    auto Condition = parseExpression();
    if (!Condition) {
        return nullptr;
    }

    if (CurrentToken_ != ')') {
        return logger_.logErrorS("Expected ')' after while condition");
    }
    getNextToken(); /* eat ')' */

    auto Body = parseStatement();
    if (!Body) {
        return nullptr;
    }

    return std::make_unique<WhileStatementAST>(
        std::move(Condition), std::move(Body));
}

std::unique_ptr<StatementAST> Parser::parseDoWhileStatement() {
    getNextToken(); /* eat 'do' */

    auto Body = parseStatement();
    if (!Body) {
        return nullptr;
    }

    if (CurrentToken_ != token_while) {
        return logger_.logErrorS("Expected 'while' after 'do' body");
    }
    getNextToken(); /* eat 'while' */

    if (CurrentToken_ != '(') {
        return logger_.logErrorS("Expected '(' after 'while'");
    }
    getNextToken(); /* eat '(' */

    auto Condition = parseExpression();
    if (!Condition) {
        return nullptr;
    }

    if (CurrentToken_ != ')') {
        return logger_.logErrorS("Expected ')' after do-while condition");
    }
    getNextToken(); /* eat ')' */

    if (CurrentToken_ != ';') {
        return logger_.logErrorS("Expected ';' after do-while statement");
    }
    getNextToken(); /* eat ';' */

    return std::make_unique<DoWhileStatementAST>(
        std::move(Body), std::move(Condition));
}

std::unique_ptr<StatementAST> Parser::parseForStatement() {
    getNextToken(); /* eat 'for' */

    if (CurrentToken_ != '(') {
        return logger_.logErrorS("Expected '(' after 'for'");
    }
    getNextToken(); /* eat '(' */

    std::unique_ptr<StatementAST> Init;
    if (CurrentToken_ == token_var) {
        Init = parseVariableDeclaration();
        if (!Init) {
            return nullptr;
        }
    } else if (CurrentToken_ == token_identifier) {
        Init = parseAssignmentStatement(/*requireSemicolon=*/false);
        if (!Init) {
            return nullptr;
        }
    } else if (CurrentToken_ != ';') {
        return logger_.logErrorS(
            "Expected variable declaration, assignment, or ';' in for initializer");
    }

    if (CurrentToken_ != ';') {
        return logger_.logErrorS("Expected ';' after for initializer");
    }
    getNextToken(); /* eat ';' */

    std::unique_ptr<ExpressionAST> Condition;
    if (CurrentToken_ != ';') {
        Condition = parseExpression();
        if (!Condition) {
            return nullptr;
        }
    }

    if (CurrentToken_ != ';') {
        return logger_.logErrorS("Expected ';' after for condition");
    }
    getNextToken(); /* eat ';' */

    std::unique_ptr<StatementAST> Step;
    if (CurrentToken_ != ')') {
        if (CurrentToken_ != token_identifier) {
            return logger_.logErrorS("Expected assignment or ')' in for step");
        }
        Step = parseAssignmentStatement(/*requireSemicolon=*/false);
        if (!Step) {
            return nullptr;
        }
    }

    if (CurrentToken_ != ')') {
        return logger_.logErrorS("Expected ')' after for clauses");
    }
    getNextToken(); /* eat ')' */

    auto Body = parseStatement();
    if (!Body) {
        return nullptr;
    }

    return std::make_unique<ForStatementAST>(
        std::move(Init),
        std::move(Condition),
        std::move(Step),
        std::move(Body));
}

std::unique_ptr<StatementAST> Parser::parseStatement() {
    switch (CurrentToken_) {
        case token_return:
            return parseReturnStatement();
        case token_var: {
            auto Decl = parseVariableDeclaration();
            if (!Decl) {
                return nullptr;
            }
            if (CurrentToken_ != ';') {
                return logger_.logErrorS("Expected ';' after variable declaration");
            }
            getNextToken(); /* eat ';' */
            return Decl;
        }
        case token_if:
            return parseIfStatement();
        case token_while:
            return parseWhileStatement();
        case token_do:
            return parseDoWhileStatement();
        case token_for:
            return parseForStatement();
        case token_identifier: {
            std::string Name = lexer_.identifier();
            getNextToken();
            if (CurrentToken_ == '(') {
                auto Expression = parseIdentifierExpressionWithName(Name);
                if (!Expression) {
                    return nullptr;
                }
                if (CurrentToken_ != ';') {
                    return logger_.logErrorS(
                        "Expected ';' after expression statement");
                }
                getNextToken();
                return std::make_unique<ExpressionStatementAST>(
                    std::move(Expression));
            }
            if (CurrentToken_ != '=') {
                return logger_.logErrorS(
                    "Expected '=' or function call in statement");
            }
            getNextToken();
            auto Value = parseExpression();
            if (!Value) {
                return nullptr;
            }
            if (CurrentToken_ != ';') {
                return logger_.logErrorS(
                    "Expected ';' after assignment statement");
            }
            getNextToken();
            return std::make_unique<AssignmentStatementAST>(
                Name, std::move(Value));
        }
        case '{':
            return parseBlock();
        default:
            return logger_.logErrorS("Expected statement in block");
    }
}

std::unique_ptr<BlockAST> Parser::parseBlock() {
    if (CurrentToken_ != '{') {
        return logger_.logErrorB("Expected '{' to start block");
    }
    getNextToken(); /* eat '{' */

    std::vector<std::unique_ptr<StatementAST>> Statements;
    while (CurrentToken_ != '}' && CurrentToken_ != token_eof) {
        auto Stmt = parseStatement();
        if (!Stmt) {
            return nullptr;
        }
        Statements.push_back(std::move(Stmt));
    }

    if (CurrentToken_ != '}') {
        return logger_.logErrorB("Expected '}' to close block");
    }
    getNextToken(); /* eat '}' */
    return std::make_unique<BlockAST>(std::move(Statements));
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

    /*
     * Viper parameters are comma-separated inside `(...)`, e.g.
     * `fn add(a, b) { return a + b; }`. Empty parameter lists `()` are valid.
     */
    std::vector<std::string> ArgNames;
    getNextToken(); /* eat '(' */
    if (CurrentToken_ != ')') {
        while (true) {
            if (CurrentToken_ != token_identifier) {
                return logger_.logErrorP("Expected parameter name.");
            }
            ArgNames.push_back(lexer_.identifier());
            getNextToken();
            if (CurrentToken_ == ')') {
                break;
            }
            if (CurrentToken_ != ',') {
                return logger_.logErrorP("Expected a ',' or ')' in prototype.");
            }
            getNextToken(); /* eat ',' */
        }
    }
    getNextToken(); /* eat ')' */
    return std::make_unique<PrototypeAST>(FnName, std::move(ArgNames));
}

std::unique_ptr<FunctionAST> Parser::parseDefinition() {
    getNextToken(); /* eat 'fn' */
    auto Proto = parsePrototype();
    if (!Proto) {
        return nullptr;
    }

    if (CurrentToken_ != '{') {
        return logger_.logErrorF("Expected '{' in function definition");
    }

    auto Body = parseBlock();
    if (!Body) {
        return nullptr;
    }
    return std::make_unique<FunctionAST>(std::move(Proto), std::move(Body));
}

std::unique_ptr<FunctionAST> Parser::parseTopLevelExpression() {
    if (auto E = parseExpression()) {
        /* Wrap bare top-level expressions in a zero-arg anonymous function for codegen. */
        auto Proto = std::make_unique<PrototypeAST>(
            "__anon_expr", std::vector<std::string>());
        return std::make_unique<FunctionAST>(
            std::move(Proto), wrapExpressionAsBlock(std::move(E)));
    }
    return nullptr;
}

std::unique_ptr<PrototypeAST> Parser::parseExtern() {
    getNextToken(); /* eat 'extern' */
    return parsePrototype();
}

bool Parser::hasDefinedFunction(const std::string& name) const {
    return definedFunctions_.find(name) != definedFunctions_.end();
}

std::size_t Parser::definedFunctionArity(const std::string& name) const {
    auto it = definedFunctions_.find(name);
    return (it != definedFunctions_.end()) ? it->second : 0;
}

void Parser::syncPrototypesToModule() {
    for (const auto& entry : functionProtos_) {
        entry.second->codegen(codegen_);
    }
}

CodegenContext::CompiledModule Parser::takeAndResetModule() {
    auto compiled = codegen_.takeModuleAndReset();
    syncPrototypesToModule();
    return compiled;
}

void Parser::handleDefinition() {
    if (auto FnAST = parseDefinition()) {
        const std::string name = FnAST->getProto()->getName();
        if (jit_ && definedFunctions_.count(name)) {
            logger_.reportError("Function cannot be redefined.");
            return;
        }
        if (auto* FnIR = FnAST->codegen(codegen_)) {
            /* Print the LLVM IR for this function definition (`define double @name(...)`). */
            std::string ir;
            llvm::raw_string_ostream os(ir);
            FnIR->print(os);
            std::fprintf(out_, "Read function definition:\n%s\n", ir.c_str());

            if (jit_) {
                const std::size_t arity = FnAST->getProto()->getArgs().size();
                functionProtos_[name] = std::make_unique<PrototypeAST>(
                    name, FnAST->getProto()->getArgs());
                auto compiled = takeAndResetModule();
                if (auto err = jit_->addModule(
                        std::move(compiled.module), std::move(compiled.context))) {
                    std::string msg = "JIT error: " + llvm::toString(std::move(err));
                    logger_.reportError(msg.c_str());
                    return;
                }
                definedFunctions_[name] = arity;
            }
        } else if (jit_) {
            /* Restore any prior extern declaration if failed FunctionAST erased it. */
            syncPrototypesToModule();
        }
    } else {
        /* Skip the bad token for basic panic-mode error recovery. */
        getNextToken();
    }
}

void Parser::handleExtern() {
    if (auto ProtoAST = parseExtern()) {
        if (auto* ProtoIR = ProtoAST->codegen(codegen_)) {
            /* Print the LLVM IR declaration (`declare double @name(...)`). */
            std::string ir;
            llvm::raw_string_ostream os(ir);
            ProtoIR->print(os);
            std::fprintf(out_, "Read extern:\n%s\n", ir.c_str());

            if (jit_) {
                const std::string name = ProtoAST->getName();
                functionProtos_[name] = std::move(ProtoAST);
            }
        }
    } else {
        getNextToken();
    }
}

void Parser::handleVariableDeclaration() {
    if (auto Decl = parseVariableDeclaration()) {
        if (CurrentToken_ != ';') {
            logger_.reportError("Expected ';' after variable declaration");
            return;
        }
        if (Decl->codegenGlobal(codegen_)) {
            std::string ir;
            llvm::raw_string_ostream os(ir);
            codegen_.module().getGlobalVariable(Decl->getName())->print(os);
            std::fprintf(out_, "Read variable declaration:\n%s\n", ir.c_str());

            if (jit_) {
                auto compiled = takeAndResetModule();
                if (auto err = jit_->addModule(
                        std::move(compiled.module), std::move(compiled.context))) {
                    std::string msg = "JIT error: " + llvm::toString(std::move(err));
                    logger_.reportError(msg.c_str());
                }
            }
        }
    } else {
        getNextToken();
    }
}

void Parser::handleTopLevelExpression() {
    if (auto FnAST = parseTopLevelExpression()) {
        if (auto* FnIR = FnAST->codegen(codegen_)) {
            if (jit_) {
                auto compiled = takeAndResetModule();
                auto result = jit_->evalModule(
                    std::move(compiled.module), std::move(compiled.context));
                if (!result) {
                    std::string msg = "JIT error: " + llvm::toString(result.takeError());
                    logger_.reportError(msg.c_str());
                } else {
                    hasEvaluatedTopLevel_ = true;
                    std::fprintf(out_, "Evaluated to %.15g\n", *result);
                }
            } else {
                /* Print the anonymous wrapper function IR (`define double @__anon_expr()`). */
                std::string ir;
                llvm::raw_string_ostream os(ir);
                FnIR->print(os);
                std::fprintf(out_, "Read top-level expression:\n%s\n", ir.c_str());

                /*
                 * Remove the temporary anonymous function from the LLVM Module so future
                 * top-level expressions can reuse `__anon_expr` without colliding.
                 */
                FnIR->eraseFromParent();
            }
        }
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
                /*
                 * Prompt before reading the next token so interactive sessions
                 * do not stall silently after statement separators.
                 */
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
            case token_var:
                handleVariableDeclaration();
                break;
            default:
                handleTopLevelExpression();
                break;
        }
    }
}

} // namespace viper
