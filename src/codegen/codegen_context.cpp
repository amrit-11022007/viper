#include "viper/codegen/codegen_context.h"

#include <llvm/ADT/APFloat.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/raw_ostream.h>

#include "viper/utils/error_logger.h"

namespace viper {

CodegenContext::CodegenContext(ErrorLogger& logger, const std::string& moduleName)
    : logger_(logger),
      /*
       * LLVMContext owns the core "global" data of LLVM's infrastructure (types,
       * constants). Module is the top-level container for IR functions, globals,
       * and symbol tables. IRBuilder tracks the current insertion point.
       */
      context_(std::make_unique<llvm::LLVMContext>()),
      module_(std::make_unique<llvm::Module>(moduleName, *context_)),
      builder_(std::make_unique<llvm::IRBuilder<>>(*context_)) {}

CodegenContext::~CodegenContext() = default;

llvm::AllocaInst* CodegenContext::createEntryBlockAlloca(llvm::Type* type,
                                                         const std::string& name) {
    llvm::BasicBlock& entryBlock = builder_->GetInsertBlock()->getParent()->getEntryBlock();
    llvm::IRBuilder<> tmpBuilder(&entryBlock, entryBlock.begin());
    return tmpBuilder.CreateAlloca(type, nullptr, name);
}

llvm::Value* CodegenContext::emitNumericCondition(llvm::Value* cond, const char* name) {
    if (!cond) {
        return nullptr;
    }
    if (cond->getType()->isPointerTy()) {
        return logger_.logErrorV("Condition must be a numeric value");
    }
    return builder_->CreateFCmpONE(
        cond, llvm::ConstantFP::get(*context_, llvm::APFloat(0.0)), name);
}

std::string CodegenContext::dumpIR() const {
    std::string ir;
    llvm::raw_string_ostream os(ir);
    /* Module::print writes textual LLVM IR assembly for every item in the module. */
    module_->print(os, nullptr);
    return ir;
}

} // namespace viper
