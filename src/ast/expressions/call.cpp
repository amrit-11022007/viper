#include "viper/ast/expressions.h"

#include <utility>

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

    /* Codegen each argument expression in order and collect its SSA Value*. */
    std::vector<llvm::Value*> ArgsV;
    ArgsV.reserve(Args_.size());
    for (const auto& Arg : Args_) {
        llvm::Value* ArgV = Arg->codegen(ctx);
        if (!ArgV) {
            return nullptr;
        }
        ArgsV.push_back(ArgV);
    }

    return ctx.builder().CreateCall(CalleeF, ArgsV, "calltmp");
}

} // namespace viper
