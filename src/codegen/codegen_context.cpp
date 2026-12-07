#include "viper/codegen/codegen_context.h"

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/raw_ostream.h>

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

std::string CodegenContext::dumpIR() const {
    std::string ir;
    llvm::raw_string_ostream os(ir);
    /* Module::print writes textual LLVM IR assembly for every item in the module. */
    module_->print(os, nullptr);
    return ir;
}

} // namespace viper
