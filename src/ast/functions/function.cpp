#include "viper/ast/function.h"

#include <utility>

#include <llvm/ADT/APFloat.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/raw_ostream.h>

#include "viper/ast/prototype.h"
#include "viper/ast/statements.h"
#include "viper/codegen/codegen_context.h"
#include "viper/codegen/type.h"
#include "viper/utils/error_logger.h"

namespace viper {

FunctionAST::FunctionAST(std::unique_ptr<PrototypeAST> Proto,
                         std::unique_ptr<BlockAST> Body)
    : Proto_(std::move(Proto)), Body_(std::move(Body)) {}

FunctionAST::~FunctionAST() = default;

llvm::Function* FunctionAST::codegen(CodegenContext& ctx) {
    /* Check for an existing declaration from a prior `extern`, or create a new one. */
    llvm::Function* TheFunction = Proto_->codegen(ctx);
    if (!TheFunction) {
        return nullptr;
    }

    /* Reject redefinition if the function already has basic blocks (i.e. a body). */
    if (!TheFunction->empty()) {
        ctx.logger().logErrorFn("Function cannot be redefined.");
        return nullptr;
    }

    /*
     * If reusing an earlier `extern` declaration, verify arity and sync parameter
     * names to the definition's names so body variable lookups match.
     */
    if (TheFunction->arg_size() != Proto_->getArgs().size()) {
        return ctx.logger().logErrorFn(
            "Function definition does not match prior extern argument count.");
    }
    unsigned Idx = 0;
    for (auto& Arg : TheFunction->args()) {
        Arg.setName(Proto_->getArgs()[Idx++]);
    }

    /*
     * Create an "entry" BasicBlock appended to TheFunction and point IRBuilder at
     * it so subsequent Create* calls append instructions into this block.
     */
    llvm::BasicBlock* BB = llvm::BasicBlock::Create(ctx.context(), "entry", TheFunction);
    ctx.builder().SetInsertPoint(BB);

    /*
     * Populate the per-function symbol table with stack-allocated storage (`alloca`)
     * for each parameter so parameters and locals are accessed uniformly and can
     * be reassigned.
     */
    ctx.namedValues().clear();
    for (auto& arg : TheFunction->args()) {
        std::string name = std::string(arg.getName());
        llvm::AllocaInst* storage = ctx.createEntryBlockAlloca(
            llvm::Type::getDoubleTy(ctx.context()),
            name);
        ctx.builder().CreateStore(&arg, storage);
        ctx.namedValues()[name] = {storage, Type::getDouble()};
    }

    /* Emit IR for the function body block; clean up the incomplete function on error. */
    if (!Body_->codegen(ctx)) {
        TheFunction->eraseFromParent();
        ctx.namedValues().clear();
        return nullptr;
    }

    /*
     * Every LLVM BasicBlock must end with a terminator; emit an implicit
     * `ret double 0.0` if the body block did not end with an explicit `return`.
     */
    if (!ctx.builder().GetInsertBlock()->hasTerminator()) {
        ctx.builder().CreateRet(llvm::ConstantFP::get(ctx.context(), llvm::APFloat(0.0)));
    }

    /*
     * Run LLVM's structural IR verifier (checks SSA dominance, types, and
     * terminators). Note: verifyFunction returns `true` when an error is found.
     */
    if (llvm::verifyFunction(*TheFunction, &llvm::errs())) {
        std::string msg = "Generated invalid LLVM IR for function: " + Proto_->getName();
        ctx.logger().logErrorFn(msg.c_str());
        TheFunction->eraseFromParent();
        ctx.namedValues().clear();
        return nullptr;
    }

    ctx.namedValues().clear();
    return TheFunction;
}

} // namespace viper
