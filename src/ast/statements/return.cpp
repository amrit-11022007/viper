#include "viper/ast/statements.h"

#include <utility>

#include "viper/ast/expression.h"
#include "viper/codegen/codegen_context.h"

namespace viper {

ReturnStatementAST::ReturnStatementAST(std::unique_ptr<ExpressionAST> Value)
    : Value_(std::move(Value)) {}

ReturnStatementAST::~ReturnStatementAST() = default;

bool ReturnStatementAST::codegen(CodegenContext& ctx) {
    /* Evaluate the return expression and terminate the current BasicBlock with `ret`. */
    llvm::Value* value = Value_->codegen(ctx);
    if (!value) {
        return false;
    }
    ctx.builder().CreateRet(value);
    return true;
}

} // namespace viper
