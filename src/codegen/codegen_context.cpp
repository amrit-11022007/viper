#include "viper/codegen/codegen_context.h"

#include <utility>
#include <vector>

#include <llvm/ADT/APFloat.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GlobalValue.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/raw_ostream.h>

#include "viper/codegen/type.h"
#include "viper/utils/error_logger.h"

namespace viper {

namespace {

llvm::Function* declareRuntimeFunction(
    llvm::Module& module,
    const std::string& name,
    llvm::Type* returnType,
    std::vector<llvm::Type*> parameters
) {
    llvm::FunctionType* functionType =
        llvm::FunctionType::get(returnType, parameters, false);
    return llvm::Function::Create(
        functionType,
        llvm::Function::ExternalLinkage,
        name,
        module);
}

void declareRuntimeFunctions(llvm::Module& module, llvm::LLVMContext& context) {
    llvm::Type* doubleType = llvm::Type::getDoubleTy(context);
    llvm::Type* pointerType = llvm::PointerType::getUnqual(context);
    llvm::Type* voidType = llvm::Type::getVoidTy(context);

    declareRuntimeFunction(module, "sqrt", doubleType, {doubleType});
    declareRuntimeFunction(module, "sin", doubleType, {doubleType});
    declareRuntimeFunction(module, "cos", doubleType, {doubleType});
    declareRuntimeFunction(module, "pow", doubleType, {doubleType, doubleType});
    declareRuntimeFunction(module, "abs", doubleType, {doubleType});

    declareRuntimeFunction(module, "emit", voidType, {doubleType});
    declareRuntimeFunction(module, "__viper_emit_string", voidType, {pointerType});
    declareRuntimeFunction(module, "absorb", doubleType, {pointerType});
    declareRuntimeFunction(
        module, "__viper_absorb_string", pointerType, {pointerType});
}

} // namespace

CodegenContext::CodegenContext(ErrorLogger& logger, const std::string& moduleName)
    : logger_(logger),
      moduleName_(moduleName),
      /*
       * LLVMContext owns the core "global" data of LLVM's infrastructure (types,
       * constants). Module is the top-level container for IR functions, globals,
       * and symbol tables. IRBuilder tracks the current insertion point.
       */
      context_(std::make_unique<llvm::LLVMContext>()),
      module_(std::make_unique<llvm::Module>(moduleName_, *context_)),
      builder_(std::make_unique<llvm::IRBuilder<>>(*context_)) {
    declareRuntimeFunctions(*module_, *context_);
}

CodegenContext::~CodegenContext() = default;

llvm::AllocaInst* CodegenContext::createEntryBlockAlloca(llvm::Type* type,
                                                         const std::string& name) {
    /*
     * Create a temporary IRBuilder positioned at the start of the function's
     * entry BasicBlock (`entryBlock.begin()`). Placing all `alloca`s in the entry
     * block allows LLVM's `mem2reg` pass to promote stack slots to SSA registers.
     */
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
    /*
     * Convert a Viper double condition to an LLVM 1-bit integer (`i1`) using
     * an ordered not-equal comparison (`fcmp one`) against 0.0: non-zero is true.
     */
    return builder_->CreateFCmpONE(
        cond, llvm::ConstantFP::get(*context_, llvm::APFloat(0.0)), name);
}

CodegenContext::CompiledModule CodegenContext::takeModuleAndReset() {
    /*
     * Destroy IRBuilder before moving context_ and module_ so it never holds a
     * dangling reference to the outgoing LLVMContext or BasicBlock.
     */
    builder_.reset();
    namedValues_.clear();

    CompiledModule out{std::move(module_), std::move(context_)};

    context_ = std::make_unique<llvm::LLVMContext>();
    module_ = std::make_unique<llvm::Module>(moduleName_, *context_);
    builder_ = std::make_unique<llvm::IRBuilder<>>(*context_);
    declareRuntimeFunctions(*module_, *context_);

    /*
     * Re-declare previously defined globals with ExternalLinkage and no
     * initializer (`external global`) so subsequent JIT modules resolve to the
     * storage already allocated in the JITDylib instead of redefining it.
     */
    for (const auto& entry : globalTypes_) {
        new llvm::GlobalVariable(
            *module_,
            getLLVMType(entry.second, *context_),
            /*isConstant=*/false,
            llvm::GlobalValue::ExternalLinkage,
            /*Initializer=*/nullptr,
            entry.first);
    }

    return out;
}

std::string CodegenContext::dumpIR() const {
    std::string ir;
    llvm::raw_string_ostream os(ir);
    /* Module::print writes textual LLVM IR assembly for every item in the module. */
    module_->print(os, nullptr);
    return ir;
}

} // namespace viper
