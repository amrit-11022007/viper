#pragma once

#include <map>
#include <memory>
#include <string>

#include <llvm/IR/IRBuilder.h>

namespace llvm {
class AllocaInst;
class LLVMContext;
class Module;
} // namespace llvm

namespace viper {

class ErrorLogger;

/*
 * Owns the core LLVM state needed to emit IR for a Viper compilation unit.
 * Replaces global LLVM pointers so each Parser or compilation unit runs isolated.
 */
class CodegenContext {
public:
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
    std::map<std::string, llvm::AllocaInst*>& namedValues() { return namedValues_; }

    ErrorLogger& logger() { return logger_; }

    /* Serializes the entire LLVM Module into human-readable LLVM IR text. */
    std::string dumpIR() const;

private:
    ErrorLogger& logger_;
    /*
     * Declaration order matters: Module and IRBuilder hold references to LLVMContext,
     * so context_ must be declared first to be destroyed last.
     */
    std::unique_ptr<llvm::LLVMContext> context_;
    std::unique_ptr<llvm::Module> module_;
    std::unique_ptr<llvm::IRBuilder<>> builder_;
    std::map<std::string, llvm::AllocaInst*> namedValues_;
};

} // namespace viper
