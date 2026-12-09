#pragma once

#include <map>
#include <memory>
#include <string>

#include <llvm/IR/IRBuilder.h>

#include "viper/types/type.h"

namespace llvm {
class AllocaInst;
class LLVMContext;
class Module;
class Type;
class Value;
} // namespace llvm

namespace viper {

struct VariableInfo {
    llvm::AllocaInst* Storage = nullptr;
    Type Vartype = Type::getDouble();
};

class ErrorLogger;

/*
 * Owns the core LLVM state needed to emit IR for a Viper compilation unit.
 * Replaces global LLVM pointers so each Parser or compilation unit runs isolated.
 */
class CodegenContext {
public:
    /*
     * Bundles an LLVM Module with its owning LLVMContext so ownership can be
     * transferred together to ViperJIT via ThreadSafeModule.
     */
    struct CompiledModule {
        std::unique_ptr<llvm::Module> module;
        std::unique_ptr<llvm::LLVMContext> context;
    };

    explicit CodegenContext(ErrorLogger& logger,
                            const std::string& moduleName = "viper jit");
    ~CodegenContext();

    /* Returns the LLVMContext that owns all types, constants, and uniqued IR objects. */
    llvm::LLVMContext& context() { return *context_; }

    /* Returns the LLVM Module holding all generated functions, globals, and externs. */
    llvm::Module& module() { return *module_; }

    /* Returns the IRBuilder cursor used to insert instructions into BasicBlocks. */
    llvm::IRBuilder<>& builder() { return *builder_; }

    /*
     * Symbol table mapping parameter and local variable names in the current
     * function to their stack-allocated llvm::AllocaInst* slots.
     */
    std::map<std::string, VariableInfo>& namedValues() { return namedValues_; }
    std::map<std::string, Type>& globalTypes() { return globalTypes_; }

    ErrorLogger& logger() { return logger_; }

    /* Creates an `alloca` at the start of the current function's entry block. */
    llvm::AllocaInst* createEntryBlockAlloca(llvm::Type* type, const std::string& name);

    /* Validates a numeric condition value and converts it to an i1 boolean. */
    llvm::Value* emitNumericCondition(llvm::Value* cond, const char* name);

    /*
     * Transfers the current Module and LLVMContext to the caller and resets
     * this CodegenContext to a fresh LLVMContext/Module/IRBuilder, preserving
     * known global variable types as external declarations in the new Module.
     */
    CompiledModule takeModuleAndReset();

    /* Serializes the entire LLVM Module into human-readable LLVM IR text. */
    std::string dumpIR() const;

private:
    ErrorLogger& logger_;
    std::string moduleName_;
    /*
     * Declaration order matters: Module and IRBuilder hold references to LLVMContext,
     * so context_ must be declared first to be destroyed last.
     */
    std::unique_ptr<llvm::LLVMContext> context_;
    std::unique_ptr<llvm::Module> module_;
    std::unique_ptr<llvm::IRBuilder<>> builder_;
    std::map<std::string, VariableInfo> namedValues_;
    std::map<std::string, Type> globalTypes_;
};

} // namespace viper
