#include "viper/ast/expressions.h"

#include <utility>

#include <llvm/ADT/APFloat.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Type.h>

#include "viper/codegen/codegen_context.h"
#include "viper/utils/error_logger.h"

namespace viper {

UnaryExpressionAST::UnaryExpressionAST(int Op, std::unique_ptr<ExpressionAST> Operand)
    : Op_(Op), Operand_(std::move(Operand)) {}

UnaryExpressionAST::~UnaryExpressionAST() = default;

llvm::Value* UnaryExpressionAST::codegen(CodegenContext& ctx) {
    llvm::Value* OperandV = Operand_->codegen(ctx);
    if (!OperandV) {
        return nullptr;
    }
    if (OperandV->getType()->isPointerTy()) {
        return ctx.logger().logErrorV("Unary operations require numeric values");
    }

    switch (Op_) {
        case '!': {
            /*
             * Logical NOT: compare against 0.0 (`fcmp oeq`) to produce an `i1`,
             * then widen it back to a Viper `double` (1.0 if zero, 0.0 otherwise)
             * via CreateUIToFP.
             */
            llvm::Value* Zero = llvm::ConstantFP::get(ctx.context(), llvm::APFloat(0.0));
            llvm::Value* IsZero = ctx.builder().CreateFCmpOEQ(OperandV, Zero, "nottmp");
            return ctx.builder().CreateUIToFP(
                IsZero, llvm::Type::getDoubleTy(ctx.context()), "booltmp");
        }
        default: {
            std::string msg = std::string("Invalid unary operator: ") + std::to_string(Op_);
            return ctx.logger().logErrorV(msg.c_str());
        }
    }
}

} // namespace viper
