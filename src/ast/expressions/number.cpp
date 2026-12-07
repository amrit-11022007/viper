#include "viper/ast/expressions.h"

#include <llvm/ADT/APFloat.h>
#include <llvm/IR/Constants.h>

#include "viper/codegen/codegen_context.h"

namespace viper {

NumberExpressionAST::NumberExpressionAST(double val) : val_(val) {}

NumberExpressionAST::~NumberExpressionAST() = default;

llvm::Value* NumberExpressionAST::codegen(CodegenContext& ctx) {
    /*
     * Numeric constants in LLVM IR are represented by ConstantFP, which wraps
     * an APFloat (Arbitrary Precision Float). Constants are uniqued and owned
     * by LLVMContext.
     */
    return llvm::ConstantFP::get(ctx.context(), llvm::APFloat(val_));
}

} // namespace viper
