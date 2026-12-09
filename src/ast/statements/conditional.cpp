#include "viper/ast/statements.h"

#include <utility>

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Function.h>

#include "viper/ast/expression.h"
#include "viper/codegen/codegen_context.h"
#include "viper/codegen/scope_guard.h"

namespace viper {

IfStatementAST::IfStatementAST(std::unique_ptr<ExpressionAST> Condition,
                               std::unique_ptr<StatementAST> Then,
                               std::unique_ptr<StatementAST> Else)
    : Condition_(std::move(Condition)),
      Then_(std::move(Then)),
      Else_(std::move(Else)) {}

IfStatementAST::~IfStatementAST() = default;

bool IfStatementAST::codegen(CodegenContext& ctx) {
    auto& Builder = ctx.builder();
    auto& Context = ctx.context();

    llvm::Value* CondV = ctx.emitNumericCondition(Condition_->codegen(ctx), "ifcond");
    if (!CondV) {
        return false;
    }

    /* Retrieve the enclosing llvm::Function* to attach new BasicBlocks to it. */
    llvm::Function* TheFunction = Builder.GetInsertBlock()->getParent();

    llvm::BasicBlock* ThenBB = llvm::BasicBlock::Create(Context, "if.then", TheFunction);
    llvm::BasicBlock* ElseBB = Else_ ? llvm::BasicBlock::Create(Context, "if.else", TheFunction) : nullptr;
    /*
     * When there is no `else`, the false edge always targets `if.end`. When
     * `else` exists, defer creating `if.end` until we know at least one branch
     * falls through without a terminator (such as `return`).
     */
    llvm::BasicBlock* MergeBB = Else_ ? nullptr : llvm::BasicBlock::Create(Context, "if.end", TheFunction);

    /* Emit conditional branch (`br i1 %ifcond, label %if.then, label %if.else`). */
    Builder.CreateCondBr(CondV, ThenBB, Else_ ? ElseBB : MergeBB);

    Builder.SetInsertPoint(ThenBB);
    {
        /* ScopeGuard snapshots and restores local variables across branch blocks. */
        ScopeGuard branchScope(ctx);
        if (!Then_->codegen(ctx)) {
            return false;
        }
    }
    /* Only emit a fallthrough branch if the branch did not already `return`. */
    const bool thenTerminated = Builder.GetInsertBlock()->hasTerminator();
    if (!thenTerminated) {
        if (!MergeBB) {
            MergeBB = llvm::BasicBlock::Create(Context, "if.end", TheFunction);
        }
        Builder.CreateBr(MergeBB);
    }

    bool elseTerminated = false;
    if (Else_) {
        /* Place ElseBB after whatever nested blocks Then_ generated for clean IR order. */
        ElseBB->moveAfter(Builder.GetInsertBlock());
        Builder.SetInsertPoint(ElseBB);
        {
            ScopeGuard branchScope(ctx);
            if (!Else_->codegen(ctx)) {
                return false;
            }
        }
        elseTerminated = Builder.GetInsertBlock()->hasTerminator();
        if (!elseTerminated) {
            if (!MergeBB) {
                MergeBB = llvm::BasicBlock::Create(Context, "if.end", TheFunction);
            }
            Builder.CreateBr(MergeBB);
        }
    }

    if (!thenTerminated || !elseTerminated) {
        MergeBB->moveAfter(Builder.GetInsertBlock());
        Builder.SetInsertPoint(MergeBB);
    }

    return true;
}

} // namespace viper
