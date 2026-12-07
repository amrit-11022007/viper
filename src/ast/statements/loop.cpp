#include "viper/ast/statements.h"

#include <utility>

#include <llvm/ADT/APFloat.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>

#include "viper/ast/expression.h"
#include "viper/codegen/codegen_context.h"
#include "viper/codegen/scope_guard.h"

namespace viper {

WhileStatementAST::WhileStatementAST(std::unique_ptr<ExpressionAST> Condition,
                                     std::unique_ptr<StatementAST> Body)
    : Condition_(std::move(Condition)), Body_(std::move(Body)) {}

WhileStatementAST::~WhileStatementAST() = default;

bool WhileStatementAST::codegen(CodegenContext& ctx) {
    auto& Builder = ctx.builder();
    auto& Context = ctx.context();

    llvm::Function* TheFunction = Builder.GetInsertBlock()->getParent();

    /*
     * Loop CFG structure:
     *   entry -> while.cond --(true)--> while.body -> while.cond
     *                       \--(false)--> while.end
     */
    llvm::BasicBlock* CondBB = llvm::BasicBlock::Create(Context, "while.cond", TheFunction);
    Builder.CreateBr(CondBB);

    Builder.SetInsertPoint(CondBB);
    llvm::Value* CondV = Condition_->codegen(ctx);
    if (!CondV) {
        return false;
    }

    CondV = Builder.CreateFCmpONE(
        CondV, llvm::ConstantFP::get(Context, llvm::APFloat(0.0)), "whilecond");

    llvm::BasicBlock* BodyBB = llvm::BasicBlock::Create(Context, "while.body", TheFunction);
    llvm::BasicBlock* EndBB = llvm::BasicBlock::Create(Context, "while.end", TheFunction);

    Builder.CreateCondBr(CondV, BodyBB, EndBB);

    Builder.SetInsertPoint(BodyBB);
    {
        ScopeGuard loopScope(ctx);
        if (!Body_->codegen(ctx)) {
            return false;
        }
    }

    if (!Builder.GetInsertBlock()->hasTerminator()) {
        Builder.CreateBr(CondBB);
    }

    EndBB->moveAfter(Builder.GetInsertBlock());
    Builder.SetInsertPoint(EndBB);
    return true;
}

DoWhileStatementAST::DoWhileStatementAST(std::unique_ptr<StatementAST> Body,
                                         std::unique_ptr<ExpressionAST> Condition)
    : Body_(std::move(Body)), Condition_(std::move(Condition)) {}

DoWhileStatementAST::~DoWhileStatementAST() = default;

bool DoWhileStatementAST::codegen(CodegenContext& ctx) {
    auto& Builder = ctx.builder();
    auto& Context = ctx.context();

    llvm::Function* TheFunction = Builder.GetInsertBlock()->getParent();

    /*
     * Loop CFG structure:
     *   entry -> dowhile.body -> dowhile.cond --(true)--> dowhile.body
     *                                         \--(false)--> dowhile.end
     */
    llvm::BasicBlock* BodyBB = llvm::BasicBlock::Create(Context, "dowhile.body", TheFunction);
    Builder.CreateBr(BodyBB);

    Builder.SetInsertPoint(BodyBB);
    {
        ScopeGuard loopScope(ctx);
        if (!Body_->codegen(ctx)) {
            return false;
        }
    }

    llvm::BasicBlock* CondBB = llvm::BasicBlock::Create(Context, "dowhile.cond", TheFunction);
    if (!Builder.GetInsertBlock()->hasTerminator()) {
        Builder.CreateBr(CondBB);
    }

    CondBB->moveAfter(Builder.GetInsertBlock());
    Builder.SetInsertPoint(CondBB);
    llvm::Value* CondV = Condition_->codegen(ctx);
    if (!CondV) {
        return false;
    }

    CondV = Builder.CreateFCmpONE(
        CondV, llvm::ConstantFP::get(Context, llvm::APFloat(0.0)), "dowhilecond");

    llvm::BasicBlock* EndBB = llvm::BasicBlock::Create(Context, "dowhile.end", TheFunction);
    Builder.CreateCondBr(CondV, BodyBB, EndBB);

    EndBB->moveAfter(Builder.GetInsertBlock());
    Builder.SetInsertPoint(EndBB);
    return true;
}

ForStatementAST::ForStatementAST(std::unique_ptr<StatementAST> Init,
                                 std::unique_ptr<ExpressionAST> Condition,
                                 std::unique_ptr<StatementAST> Step,
                                 std::unique_ptr<StatementAST> Body)
    : Init_(std::move(Init)),
      Condition_(std::move(Condition)),
      Step_(std::move(Step)),
      Body_(std::move(Body)) {}

ForStatementAST::~ForStatementAST() = default;

bool ForStatementAST::codegen(CodegenContext& ctx) {
    auto& Builder = ctx.builder();
    auto& Context = ctx.context();

    llvm::Function* TheFunction = Builder.GetInsertBlock()->getParent();

    /*
     * Loop CFG structure:
     *   entry -> (init) -> for.cond --(true)--> for.body -> (for.step) -> for.cond
     *                               \--(false)--> for.end
     */
    ScopeGuard loopHeaderScope(ctx);

    if (Init_ && !Init_->codegen(ctx)) {
        return false;
    }

    llvm::BasicBlock* CondBB = llvm::BasicBlock::Create(Context, "for.cond", TheFunction);
    Builder.CreateBr(CondBB);

    Builder.SetInsertPoint(CondBB);
    llvm::BasicBlock* BodyBB = llvm::BasicBlock::Create(Context, "for.body", TheFunction);
    llvm::BasicBlock* EndBB = llvm::BasicBlock::Create(Context, "for.end", TheFunction);

    if (Condition_) {
        llvm::Value* CondV = Condition_->codegen(ctx);
        if (!CondV) {
            return false;
        }
        CondV = Builder.CreateFCmpONE(
            CondV, llvm::ConstantFP::get(Context, llvm::APFloat(0.0)), "forcond");
        Builder.CreateCondBr(CondV, BodyBB, EndBB);
    } else {
        Builder.CreateBr(BodyBB);
    }

    Builder.SetInsertPoint(BodyBB);
    {
        ScopeGuard bodyScope(ctx);
        if (!Body_->codegen(ctx)) {
            return false;
        }
    }

    if (Step_) {
        llvm::BasicBlock* StepBB = llvm::BasicBlock::Create(Context, "for.step", TheFunction);
        if (!Builder.GetInsertBlock()->hasTerminator()) {
            Builder.CreateBr(StepBB);
        }

        StepBB->moveAfter(Builder.GetInsertBlock());
        Builder.SetInsertPoint(StepBB);
        if (!Step_->codegen(ctx)) {
            return false;
        }
    }

    if (!Builder.GetInsertBlock()->hasTerminator()) {
        Builder.CreateBr(CondBB);
    }

    EndBB->moveAfter(Builder.GetInsertBlock());
    Builder.SetInsertPoint(EndBB);
    return true;
}

} // namespace viper
