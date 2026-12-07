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

} // namespace viper
