#include "viper/ast/expressions.h"

#include <utility>

#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Module.h>

#include "viper/codegen/codegen_context.h"
#include "viper/utils/error_logger.h"

namespace viper {

CallExpressionAST::CallExpressionAST(const std::string& Callee,
                                     std::vector<std::unique_ptr<ExpressionAST>> Args)
    : Callee_(Callee), Args_(std::move(Args)) {}

CallExpressionAST::~CallExpressionAST() = default;

llvm::Value* CallExpressionAST::codegen(CodegenContext& ctx) {
    if (Callee_ == "emit") {
        if (Args_.size() != 1) {
            return ctx.logger().logErrorV(
                "emit expects exactly one argument");
        }

        llvm::Value* ArgV = Args_[0]->codegen(ctx);
        if (!ArgV) {
            return nullptr;
        }

        const char* runtimeName =
            ArgV->getType()->isPointerTy() ? "__viper_emit_string" : "emit";
        llvm::Function* RuntimeFn = ctx.module().getFunction(runtimeName);
        if (!RuntimeFn) {
            return ctx.logger().logErrorV(
                "emit runtime function is not declared");
        }
        if (!ArgV->getType()->isDoubleTy() &&
            !ArgV->getType()->isPointerTy()) {
            return ctx.logger().logErrorV(
                "emit expects a number or string");
        }
        return ctx.builder().CreateCall(RuntimeFn, {ArgV});
    }

    if (Callee_ == "absorb") {
        if (Args_.size() != 1 && Args_.size() != 2) {
            return ctx.logger().logErrorV(
                "absorb expects a prompt and optional type");
        }

        llvm::Value* PromptV = Args_[0]->codegen(ctx);
        if (!PromptV || !PromptV->getType()->isPointerTy()) {
            return ctx.logger().logErrorV(
                "absorb prompt must be a string");
        }

        const char* runtimeName = "absorb";
        if (Args_.size() == 2) {
            const auto* typeArg =
                dynamic_cast<const StringExpressionAST*>(Args_[1].get());
            if (!typeArg ||
                (typeArg->getValue() != "number" &&
                 typeArg->getValue() != "string")) {
                return ctx.logger().logErrorV(
                    "absorb type must be \"number\" or \"string\"");
            }
            if (typeArg->getValue() == "string") {
                runtimeName = "__viper_absorb_string";
            }
        }

        llvm::Function* RuntimeFn = ctx.module().getFunction(runtimeName);
        if (!RuntimeFn) {
            return ctx.logger().logErrorV(
                "absorb runtime function is not declared");
        }
        return ctx.builder().CreateCall(RuntimeFn, {PromptV}, "calltmp");
    }

    /*
     * Look up the callee by name in the Module's symbol table (covers both
     * `extern` declarations and previously defined `fn` functions).
     */
    llvm::Function* CalleeF = ctx.module().getFunction(Callee_);
    if (!CalleeF) {
        std::string msg = "Unknown function referenced: " + Callee_;
        return ctx.logger().logErrorV(msg.c_str());
    }

    /* Verify argument arity before emitting the call so LLVM IR stays well-typed. */
    if (CalleeF->arg_size() != Args_.size()) {
        std::string msg = "Incorrect number of arguments passed to function: " + Callee_;
        return ctx.logger().logErrorV(msg.c_str());
    }

    /* Codegen each argument expression in order and check its LLVM Type against FunctionType. */
    std::vector<llvm::Value*> ArgsV;
    ArgsV.reserve(Args_.size());
    llvm::FunctionType* fnType = CalleeF->getFunctionType();
    for (std::size_t i = 0; i < Args_.size(); ++i) {
        llvm::Value* ArgV = Args_[i]->codegen(ctx);
        if (!ArgV) {
            return nullptr;
        }
        if (ArgV->getType() != fnType->getParamType(i)) {
            std::string msg = "Type mismatch in argument " + std::to_string(i + 1) +
                              " passed to function: " + Callee_;
            return ctx.logger().logErrorV(msg.c_str());
        }
        ArgsV.push_back(ArgV);
    }

    /* IRBuilder::CreateCall emits a `call` instruction invoking CalleeF with ArgsV. */
    return ctx.builder().CreateCall(CalleeF, ArgsV);
}

} // namespace viper
