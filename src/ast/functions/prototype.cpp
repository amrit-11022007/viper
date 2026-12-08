#include "viper/ast/prototype.h"

#include <utility>

#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Type.h>

#include "viper/codegen/codegen_context.h"
#include "viper/utils/error_logger.h"

namespace viper {

PrototypeAST::PrototypeAST(const std::string& Name, std::vector<std::string> Args)
    : Name_(Name), Args_(std::move(Args)) {}

PrototypeAST::~PrototypeAST() = default;

llvm::Function* PrototypeAST::codegen(CodegenContext& ctx) {
    /*
     * Reuse an existing declaration if this prototype was already declared,
     * ensuring the parameter count matches so we do not emit duplicate symbols.
     */
    if (llvm::Function* Existing = ctx.module().getFunction(Name_)) {
        if (Existing->arg_size() != Args_.size()) {
            std::string msg = "Function '" + Name_ + "' redeclared with different number of args";
            return ctx.logger().logErrorFn(msg.c_str());
        }
        /* If this was an `extern` declaration (empty body), sync its parameter names. */
        if (Existing->empty()) {
            unsigned Idx = 0;
            for (auto& Arg : Existing->args()) {
                Arg.setName(Args_[Idx++]);
            }
        }
        return Existing;
    }

    if (ctx.module().getNamedValue(Name_)) {
        std::string msg = "Symbol '" + Name_ + "' is already declared";
        return ctx.logger().logErrorFn(msg.c_str());
    }

    /* Create a vector of N LLVM `double` types, one for each parameter in the prototype. */
    std::vector<llvm::Type*> Doubles(Args_.size(), llvm::Type::getDoubleTy(ctx.context()));

    /* Build a FunctionType taking N doubles and returning a double (isVarArg = false). */
    llvm::FunctionType* FT = llvm::FunctionType::get(
        llvm::Type::getDoubleTy(ctx.context()), Doubles, false);

    /*
     * Create the IR Function inside ctx.module(). ExternalLinkage makes the
     * symbol visible outside this module and lets it resolve to C/library functions.
     */
    llvm::Function* F = llvm::Function::Create(
        FT, llvm::Function::ExternalLinkage, Name_, &ctx.module());

    /*
     * Attach source parameter names to LLVM Argument objects for readable IR
     * and so FunctionAST::codegen() can populate namedValues() using those names.
     */
    unsigned Idx = 0;
    for (auto& Arg : F->args()) {
        Arg.setName(Args_[Idx++]);
    }

    return F;
}

} // namespace viper
