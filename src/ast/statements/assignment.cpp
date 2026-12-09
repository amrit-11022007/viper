#include "viper/ast/statements.h"

#include <utility>

#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Type.h>

#include "viper/ast/expression.h"
#include "viper/codegen/codegen_context.h"
#include "viper/codegen/type.h"
#include "viper/utils/error_logger.h"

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
        Type valueType = getValueType(value);
        if (valueType != it->second.Vartype) {
            ctx.logger().reportError("Cannot assign a value of a different type");
            return false;
        }
        /* IRBuilder::CreateStore emits a `store` instruction into the AllocaInst slot. */
        ctx.builder().CreateStore(value, it->second.Storage);
        return true;
    }

    /* Fall back to a module-level GlobalVariable if no local variable matches. */
    if (llvm::GlobalVariable* global = ctx.module().getGlobalVariable(Name_)) {
        auto typeIt = ctx.globalTypes().find(Name_);
        /* GlobalVariable::getValueType() returns the stored value type (not `ptr`). */
        Type globalType = (typeIt != ctx.globalTypes().end())
            ? typeIt->second
            : (global->getValueType()->isPointerTy() ? Type::getString() : Type::getDouble());
        if (getValueType(value) != globalType) {
            ctx.logger().reportError("Cannot assign a value of a different type");
            return false;
        }
        ctx.builder().CreateStore(value, global);
        return true;
    }

    /* Implicitly declare a new local stack slot in the entry block on first assignment. */
    Type valueType = getValueType(value);
    llvm::AllocaInst* storage = ctx.createEntryBlockAlloca(
        getLLVMType(valueType, ctx.context()),
        Name_);
    ctx.builder().CreateStore(value, storage);
    namedValues[Name_] = {storage, valueType};
    return true;
}

} // namespace viper
