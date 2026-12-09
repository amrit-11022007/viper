#include "viper/ast/statements.h"

#include <utility>

#include <llvm/ADT/APFloat.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/GlobalValue.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Type.h>

#include "viper/ast/expression.h"
#include "viper/ast/expressions.h"
#include "viper/codegen/codegen_context.h"
#include "viper/codegen/constant_eval.h"
#include "viper/codegen/type.h"
#include "viper/utils/error_logger.h"

namespace viper {

VariableDeclarationAST::VariableDeclarationAST(std::string Name,
                                               std::unique_ptr<ExpressionAST> Initializer)
    : Name_(std::move(Name)), Initializer_(std::move(Initializer)) {}

VariableDeclarationAST::~VariableDeclarationAST() = default;

bool VariableDeclarationAST::codegen(CodegenContext& ctx) {
    auto& namedValues = ctx.namedValues();
    if (namedValues.find(Name_) != namedValues.end()) {
        std::string msg = "Variable '" + Name_ + "' is already declared";
        ctx.logger().reportError(msg.c_str());
        return false;
    }

    llvm::Value* value = Initializer_->codegen(ctx);
    if (!value) {
        return false;
    }

    /* Infer the local variable's type from its initializer and allocate an entry alloca. */
    Type valueType = getValueType(value);
    llvm::AllocaInst* storage = ctx.createEntryBlockAlloca(
        getLLVMType(valueType, ctx.context()),
        Name_);
    ctx.builder().CreateStore(value, storage);
    namedValues[Name_] = {storage, valueType};
    return true;
}

bool VariableDeclarationAST::codegenGlobal(CodegenContext& ctx) {
    /* Module::getNamedValue checks both GlobalVariables and Functions for name collisions. */
    if (ctx.module().getNamedValue(Name_)) {
        std::string msg = "Variable '" + Name_ + "' is already declared";
        ctx.logger().reportError(msg.c_str());
        return false;
    }

    if (const auto* stringInitializer =
            dynamic_cast<const StringExpressionAST*>(Initializer_.get())) {
        /*
         * Emit a null-terminated ConstantDataArray (`[N x i8]`) stored in a
         * private read-only global, then point the mutable ExternalLinkage
         * pointer global `@Name_` at that backing buffer. Note that passing
         * `ctx.module()` to `new llvm::GlobalVariable(...)` transfers ownership
         * of the GlobalVariable directly to the LLVM Module.
         */
        auto* chars = llvm::ConstantDataArray::getString(
            ctx.context(), stringInitializer->getValue(), true);
        auto* charsGlobal = new llvm::GlobalVariable(
            ctx.module(),
            chars->getType(),
            true,
            llvm::GlobalValue::PrivateLinkage,
            chars,
            Name_ + ".str");
        new llvm::GlobalVariable(
            ctx.module(),
            getLLVMType(Type::getString(), ctx.context()),
            false,
            llvm::GlobalValue::ExternalLinkage,
            charsGlobal,
            Name_);
        ctx.globalTypes()[Name_] = Type::getString();
        return true;
    }

    double value = 0.0;
    if (!evaluateConstantExpression(*Initializer_, value)) {
        ctx.logger().reportError("Global variable initializer must be a constant expression");
        return false;
    }

    /* Wrap the compile-time double in ConstantFP and attach an ExternalLinkage global. */
    auto* initializer = llvm::ConstantFP::get(ctx.context(), llvm::APFloat(value));
    new llvm::GlobalVariable(
        ctx.module(),
        llvm::Type::getDoubleTy(ctx.context()),
        false,
        llvm::GlobalValue::ExternalLinkage,
        initializer,
        Name_);
    ctx.globalTypes()[Name_] = Type::getDouble();
    return true;
}

} // namespace viper
