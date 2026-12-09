#include "viper/ast/statements.h"

#include <utility>

#include "viper/ast/expression.h"
#include "viper/codegen/codegen_context.h"
#include "viper/utils/error_logger.h"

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
    if (value->getType()->isPointerTy()) {
        ctx.logger().reportError("String values cannot be returned from the current double functions");
        return false;
    }
    /* IRBuilder::CreateRet emits the `ret double ...` BasicBlock terminator. */
    ctx.builder().CreateRet(value);
    return true;
}

} // namespace viper
