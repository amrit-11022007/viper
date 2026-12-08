#include "viper/ast/expressions.h"

#include <utility>

#include <llvm/IR/Instructions.h>
#include <llvm/IR/Type.h>

#include "viper/codegen/codegen_context.h"
#include "viper/lexer/token.h"
#include "viper/utils/error_logger.h"

namespace viper {

BinaryExpressionAST::BinaryExpressionAST(int Op,
                                         std::unique_ptr<ExpressionAST> LHS,
                                         std::unique_ptr<ExpressionAST> RHS)
    : Op_(Op), LHS_(std::move(LHS)), RHS_(std::move(RHS)) {}

BinaryExpressionAST::~BinaryExpressionAST() = default;

llvm::Value* BinaryExpressionAST::codegen(CodegenContext& ctx) {
    /* Recursively emit IR for both operands before emitting the binary instruction. */
    llvm::Value* L = LHS_->codegen(ctx);
    llvm::Value* R = RHS_->codegen(ctx);
    if (!L || !R) {
        return nullptr;
    }
    if (L->getType()->isPointerTy() || R->getType()->isPointerTy()) {
        return ctx.logger().logErrorV("Binary operations require numeric values");
    }

    /*
     * Because Viper has only one runtime type (64-bit double), convert the i1
     * comparison result into 0.0 or 1.0 using an unsigned int-to-float cast.
     */
    auto emitCmp = [&](llvm::CmpInst::Predicate pred) -> llvm::Value* {
        llvm::Value* cmp = ctx.builder().CreateFCmp(pred, L, R, "cmptmp");
        return ctx.builder().CreateUIToFP(
            cmp, llvm::Type::getDoubleTy(ctx.context()), "booltmp");
    };

    /*
     * Trailing name hints ("addtmp", etc.) are optional SSA register names; LLVM
     * automatically disambiguates repeats. If both operands are ConstantFP,
     * IRBuilder constant-folds the operation at IR construction time.
     */
    switch (Op_) {
        case '+':
            return ctx.builder().CreateFAdd(L, R, "addtmp");
        case '-':
            return ctx.builder().CreateFSub(L, R, "subtmp");
        case '*':
            return ctx.builder().CreateFMul(L, R, "multmp");
        case '/':
            return ctx.builder().CreateFDiv(L, R, "divtmp");
        case '%':
            return ctx.builder().CreateFRem(L, R, "modtmp");
        case '<':
            /* FCmpULT performs an unordered less-than comparison on doubles. */
            return emitCmp(llvm::CmpInst::FCMP_ULT);
        case '>':
            return emitCmp(llvm::CmpInst::FCMP_OGT);
        case token_less_equal:
            return emitCmp(llvm::CmpInst::FCMP_OLE);
        case token_greater_equal:
            return emitCmp(llvm::CmpInst::FCMP_OGE);
        case token_equal:
            return emitCmp(llvm::CmpInst::FCMP_OEQ);
        case token_not_equal:
            return emitCmp(llvm::CmpInst::FCMP_ONE);
        default: {
            std::string msg = std::string("Invalid binary operator: ") + std::to_string(Op_);
            return ctx.logger().logErrorV(msg.c_str());
        }
    }
}

} // namespace viper
