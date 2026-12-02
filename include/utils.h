#pragma once

#include <cstdio>
#include <memory>
#include <llvm/IR/Value.h>
#include "ast.h"

namespace viper {

// Centralizes diagnostic reporting and tracks total parse/codegen error count.
class ErrorLogger {
public:
    explicit ErrorLogger(std::FILE* out = stderr);

    std::unique_ptr<ExpressionAST> logError(const char* str);
    std::unique_ptr<StatementAST> logErrorS(const char* str);
    std::unique_ptr<BlockAST> logErrorB(const char* str);
    std::unique_ptr<PrototypeAST> logErrorP(const char* str);
    std::unique_ptr<FunctionAST> logErrorF(const char* str);

    // Convenience helper for LLVM expression codegen methods returning llvm::Value*.
    llvm::Value* logErrorV(const char* str);

    // Convenience helper for LLVM prototype/function codegen methods returning llvm::Function*.
    llvm::Function* logErrorFn(const char* str);

    int errorCount() const { return errorCount_; }
    void resetErrorCount() { errorCount_ = 0; }

private:
    std::FILE* out_;
    int errorCount_ = 0;
};

} // namespace viper
