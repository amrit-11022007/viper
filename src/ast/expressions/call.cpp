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
    return ctx.builder().CreateCall(CalleeF, ArgsV, "calltmp");
}

} // namespace viper
