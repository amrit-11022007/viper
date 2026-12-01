#pragma once

#include <cstdio>
#include <memory>
#include "ast.h"

namespace viper {

class ErrorLogger {
public:
    explicit ErrorLogger(std::FILE* out = stderr);

    std::unique_ptr<ExpressionAST> logError(const char* str);
    std::unique_ptr<PrototypeAST> logErrorP(const char* str);
    std::unique_ptr<FunctionAST> logErrorF(const char* str);

    int errorCount() const { return errorCount_; }
    void resetErrorCount() { errorCount_ = 0; }

private:
    std::FILE* out_;
    int errorCount_ = 0;
};

} // namespace viper
