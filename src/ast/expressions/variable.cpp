#include "viper/ast/expressions.h"

#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Type.h>

#include "viper/codegen/codegen_context.h"
#include "viper/utils/error_logger.h"

namespace viper {

VariableExpressionAST::VariableExpressionAST(const std::string& Name) : Name_(Name) {}

VariableExpressionAST::~VariableExpressionAST() = default;

llvm::Value* VariableExpressionAST::codegen(CodegenContext& ctx) {
    /*
     * Look up the variable's stack slot (`alloca`) in the current function's
     * symbol table first, falling back to module-level global variables.
     */
    auto it = ctx.namedValues().find(Name_);
    if (it != ctx.namedValues().end()) {
        return ctx.builder().CreateLoad(
            llvm::Type::getDoubleTy(ctx.context()),
            it->second,
            Name_.c_str());
    }

    if (llvm::GlobalVariable* global = ctx.module().getGlobalVariable(Name_)) {
        return ctx.builder().CreateLoad(
            llvm::Type::getDoubleTy(ctx.context()),
            global,
            Name_.c_str());
    }

    std::string msg = "Unknown variable name: " + Name_;
    return ctx.logger().logErrorV(msg.c_str());
}

} // namespace viper
