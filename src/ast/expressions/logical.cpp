#include "viper/ast/expressions.h"

#include <utility>

#include <llvm/ADT/APFloat.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Type.h>

#include "viper/codegen/codegen_context.h"
#include "viper/lexer/token.h"
#include "viper/utils/error_logger.h"

namespace viper {

LogicalExpressionAST::LogicalExpressionAST(int Op,
                                           std::unique_ptr<ExpressionAST> LHS,
                                           std::unique_ptr<ExpressionAST> RHS)
    : Op_(Op), LHS_(std::move(LHS)), RHS_(std::move(RHS)) {}

LogicalExpressionAST::~LogicalExpressionAST() = default;

llvm::Value* LogicalExpressionAST::codegen(CodegenContext& ctx) {
    auto& Builder = ctx.builder();
    auto& Context = ctx.context();

    if (Op_ != token_logical_and && Op_ != token_logical_or) {
        std::string msg = "Invalid logical operator: " + std::to_string(Op_);
        return ctx.logger().logErrorV(msg.c_str());
    }

    llvm::Value* L = LHS_->codegen(ctx);
    if (!L) {
        return nullptr;
    }
    if (L->getType()->isPointerTy()) {
        return ctx.logger().logErrorV("Logical operations require numeric values");
    }

    /*
     * Short-circuiting CFG for `&&` and `||`:
     *   LHSBlock --(cond)--> RHSBB (evaluate RHS, convert to 0.0/1.0) --> MergeBB (PHI)
     *            \-------------------------------------------------------> MergeBB (0.0 or 1.0)
     */
    llvm::Value* Zero = llvm::ConstantFP::get(Context, llvm::APFloat(0.0));
    llvm::Value* LCond = Builder.CreateFCmpONE(L, Zero, "tobool");

    llvm::Function* TheFunction = Builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* LHSBlock = Builder.GetInsertBlock();

    const bool isAnd = (Op_ == token_logical_and);
    /* Create BasicBlocks attached to TheFunction for RHS evaluation and merge. */
    llvm::BasicBlock* RHSBB = llvm::BasicBlock::Create(
        Context, isAnd ? "and.rhs" : "or.rhs", TheFunction);
    llvm::BasicBlock* MergeBB = llvm::BasicBlock::Create(
        Context, isAnd ? "and.end" : "or.end", TheFunction);

    if (isAnd) {
        Builder.CreateCondBr(LCond, RHSBB, MergeBB);
    } else {
        Builder.CreateCondBr(LCond, MergeBB, RHSBB);
    }

    Builder.SetInsertPoint(RHSBB);
    llvm::Value* R = RHS_->codegen(ctx);
    if (!R) {
        return nullptr;
    }
    if (R->getType()->isPointerTy()) {
        return ctx.logger().logErrorV("Logical operations require numeric values");
    }
    llvm::Value* RCond = Builder.CreateFCmpONE(R, Zero, "tobool");
    llvm::Value* RBool = Builder.CreateUIToFP(
        RCond, llvm::Type::getDoubleTy(Context), "booltmp");
    /* Re-read the insert block because nested short-circuiting may have changed it. */
    llvm::BasicBlock* RHSFinalBlock = Builder.GetInsertBlock();
    Builder.CreateBr(MergeBB);

    /* Keep MergeBB ordered after RHSFinalBlock in IR output, then emit PHI node. */
    MergeBB->moveAfter(RHSFinalBlock);
    Builder.SetInsertPoint(MergeBB);
    /*
     * PHINode selects the SSA value based on which predecessor BasicBlock
     * branched into MergeBB: the short-circuit constant from LHSBlock, or RBool
     * from RHSFinalBlock.
     */
    llvm::PHINode* PN = Builder.CreatePHI(
        llvm::Type::getDoubleTy(Context), 2, isAnd ? "andtmp" : "ortmp");

    llvm::Value* ShortCircuitVal = llvm::ConstantFP::get(
        Context, llvm::APFloat(isAnd ? 0.0 : 1.0));
    PN->addIncoming(ShortCircuitVal, LHSBlock);
    PN->addIncoming(RBool, RHSFinalBlock);
    return PN;
}

} // namespace viper
