#include "viper/ast/statements.h"

#include <utility>

#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Type.h>

#include "viper/ast/expression.h"
#include "viper/codegen/codegen_context.h"

namespace viper {

AssignmentStatementAST::AssignmentStatementAST(std::string Name,
                                               std::unique_ptr<ExpressionAST> Value)
    : Name_(std::move(Name)), Value_(std::move(Value)) {}

AssignmentStatementAST::~AssignmentStatementAST() = default;

bool AssignmentStatementAST::codegen(CodegenContext& ctx) {
    /* Evaluate the right-hand side expression before updating or allocating storage. */
    llvm::Value* value = Value_->codegen(ctx);
    if (!value) {
        return false;
    }

    /* Prefer a local slot, then an existing global; otherwise create a new local. */
    auto& namedValues = ctx.namedValues();
    auto it = namedValues.find(Name_);
    if (it != namedValues.end()) {
        ctx.builder().CreateStore(value, it->second);
        return true;
    }

    if (llvm::GlobalVariable* global = ctx.module().getGlobalVariable(Name_)) {
        ctx.builder().CreateStore(value, global);
        return true;
    }

    llvm::AllocaInst* storage = ctx.builder().CreateAlloca(
        llvm::Type::getDoubleTy(ctx.context()),
        nullptr,
        Name_);
    ctx.builder().CreateStore(value, storage);
    namedValues[Name_] = storage;
    return true;
}

} // namespace viper
