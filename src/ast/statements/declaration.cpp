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
#include "viper/codegen/codegen_context.h"
#include "viper/codegen/constant_eval.h"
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

    llvm::AllocaInst* storage = ctx.builder().CreateAlloca(
        llvm::Type::getDoubleTy(ctx.context()),
        nullptr,
        Name_);
    ctx.builder().CreateStore(value, storage);
    namedValues[Name_] = storage;
    return true;
}

bool VariableDeclarationAST::codegenGlobal(CodegenContext& ctx) {
    if (ctx.module().getNamedValue(Name_)) {
        std::string msg = "Variable '" + Name_ + "' is already declared";
        ctx.logger().reportError(msg.c_str());
        return false;
    }

    double value = 0.0;
    if (!evaluateConstantExpression(*Initializer_, value)) {
        ctx.logger().reportError("Global variable initializer must be a constant expression");
        return false;
    }

    auto* initializer = llvm::ConstantFP::get(ctx.context(), llvm::APFloat(value));
    new llvm::GlobalVariable(
        ctx.module(),
        llvm::Type::getDoubleTy(ctx.context()),
        false,
        llvm::GlobalValue::ExternalLinkage,
        initializer,
        Name_);
    return true;
}

} // namespace viper
