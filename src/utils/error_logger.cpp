#include "viper/utils/error_logger.h"

#include "viper/ast/expressions.h"
#include "viper/ast/function.h"
#include "viper/ast/prototype.h"
#include "viper/ast/statements.h"

namespace viper {

ErrorLogger::ErrorLogger(std::FILE* out) : out_(out) {}

void ErrorLogger::reportError(const char* str) {
    std::fprintf(out_, "Error: %s\n", str);
    ++errorCount_;
}

std::unique_ptr<ExpressionAST> ErrorLogger::logError(const char* str) {
    reportError(str);
    return nullptr;
}

std::unique_ptr<StatementAST> ErrorLogger::logErrorS(const char* str) {
    logError(str);
    return nullptr;
}

std::unique_ptr<BlockAST> ErrorLogger::logErrorB(const char* str) {
    logError(str);
    return nullptr;
}

std::unique_ptr<PrototypeAST> ErrorLogger::logErrorP(const char* str) {
    logError(str);
    return nullptr;
}

std::unique_ptr<FunctionAST> ErrorLogger::logErrorF(const char* str) {
    logError(str);
    return nullptr;
}

llvm::Value* ErrorLogger::logErrorV(const char* str) {
    logError(str);
    return nullptr;
}

llvm::Function* ErrorLogger::logErrorFn(const char* str) {
    logError(str);
    return nullptr;
}

} // namespace viper
