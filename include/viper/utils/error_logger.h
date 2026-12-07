#pragma once

#include <cstdio>
#include <memory>

namespace llvm {
class Function;
class Value;
} // namespace llvm

namespace viper {

class BlockAST;
class ExpressionAST;
class FunctionAST;
class PrototypeAST;
class StatementAST;

/*
 * Centralizes diagnostic reporting and tracks the total number of parse and
 * codegen errors emitted during a compilation or REPL session.
 */
class ErrorLogger {
public:
    explicit ErrorLogger(std::FILE* out = stderr);

    /* Emits an error message and increments errorCount_ without creating an AST pointer. */
    void reportError(const char* str);

    std::unique_ptr<ExpressionAST> logError(const char* str);
    std::unique_ptr<StatementAST> logErrorS(const char* str);
    std::unique_ptr<BlockAST> logErrorB(const char* str);
    std::unique_ptr<PrototypeAST> logErrorP(const char* str);
    std::unique_ptr<FunctionAST> logErrorF(const char* str);

    /* Convenience helpers for LLVM codegen methods returning IR pointers. */
    llvm::Value* logErrorV(const char* str);
    llvm::Function* logErrorFn(const char* str);

    int errorCount() const { return errorCount_; }
    void resetErrorCount() { errorCount_ = 0; }

private:
    std::FILE* out_;
    int errorCount_ = 0;
};

} // namespace viper
