#include "viper/ast/expressions.h"

#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Type.h>

#include "viper/codegen/codegen_context.h"
#include "viper/codegen/type.h"
#include "viper/utils/error_logger.h"

namespace viper {

VariableExpressionAST::VariableExpressionAST(const std::string& Name) : Name_(Name) {}

VariableExpressionAST::~VariableExpressionAST() = default;

llvm::Value* VariableExpressionAST::codegen(CodegenContext& ctx) {
    /*
     * Look up the variable's stack slot (`alloca`) in the current function's
     * symbol table first, falling back to module-level global variables.
     * Because LLVM opaque pointers (`ptr`) do not carry pointee types, CreateLoad
     * requires the explicit LLVM Type to load from the storage pointer.
     */
    auto it = ctx.namedValues().find(Name_);
    if (it != ctx.namedValues().end()) {
        return ctx.builder().CreateLoad(
            getLLVMType(it->second.Vartype, ctx.context()),
            it->second.Storage,
            Name_.c_str());
    }

    /* Module::getGlobalVariable returns the GlobalVariable* if declared/defined. */
    if (llvm::GlobalVariable* global = ctx.module().getGlobalVariable(Name_)) {
        Type type = ctx.globalTypes().count(Name_)
            ? ctx.globalTypes().at(Name_)
            : Type::getDouble();
        return ctx.builder().CreateLoad(
            getLLVMType(type, ctx.context()),
            global,
            Name_.c_str());
    }

    std::string msg = "Unknown variable name: " + Name_;
    return ctx.logger().logErrorV(msg.c_str());
}

} // namespace viper
