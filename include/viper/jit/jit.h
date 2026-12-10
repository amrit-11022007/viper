#pragma once

#include <memory>

#include <llvm/ADT/StringRef.h>
#include <llvm/ExecutionEngine/Orc/Core.h>
#include <llvm/ExecutionEngine/Orc/LLJIT.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/Error.h>
#include <llvm/TargetParser/Triple.h>

namespace viper {

/*
 * ORC-based Just-In-Time (JIT) compiler wrapping llvm::orc::LLJIT.
 * Compiles emitted LLVM Modules to native machine code in memory and exposes
 * symbols for immediate execution in the Viper REPL and file runner.
 */
class ViperJIT {
public:
    ViperJIT();
    ~ViperJIT();

    ViperJIT(const ViperJIT&) = delete;
    ViperJIT& operator=(const ViperJIT&) = delete;

    /*
     * Transfers ownership of a Module and its LLVMContext into LLJIT's Main
     * JITDylib. Persistent definitions (functions and globals) stay live until
     * the ViperJIT instance is destroyed.
     */
    llvm::Error addModule(
        std::unique_ptr<llvm::Module> Module,
        std::unique_ptr<llvm::LLVMContext> Context
    );

    /*
     * Transfers ownership of a Module and its LLVMContext into LLJIT's Main
     * JITDylib under an explicit ResourceTracker so the module's compiled code
     * and symbols can be unloaded later via RT->remove().
     */
    llvm::Error addModule(
        llvm::orc::ResourceTrackerSP RT,
        std::unique_ptr<llvm::Module> Module,
        std::unique_ptr<llvm::LLVMContext> Context
    );

    /* Registers the native runtime functions exposed to generated LLVM IR. */
    llvm::Error registerRuntimeFunctions();

    /* Creates a ResourceTracker bound to LLJIT's Main JITDylib. */
    llvm::orc::ResourceTrackerSP createResourceTracker();

    /*
     * Compiles a temporary module under a dedicated ResourceTracker, looks up
     * and calls `EntryPoint` (signature `double()`), and unloads the module
     * afterwards to prevent symbol collisions and JIT memory leaks.
     */
    llvm::Expected<double> evalModule(
        std::unique_ptr<llvm::Module> Module,
        std::unique_ptr<llvm::LLVMContext> Context,
        llvm::StringRef EntryPoint = "__anon_expr"
    );

    /* Looks up a zero-argument `double()` function by IR name and executes it. */
    llvm::Expected<double> runFunction(llvm::StringRef Name);

    /* Convenience helper that looks up and executes Viper's `main()` function. */
    llvm::Expected<double> runMain();

    /* Returns the host target DataLayout configured on the underlying LLJIT. */
    const llvm::DataLayout& getDataLayout() const;

    /* Returns the host target Triple configured on the underlying LLJIT. */
    const llvm::Triple& getTargetTriple() const;

private:
    llvm::Error addModuleImpl(
        llvm::orc::ResourceTrackerSP RT,
        std::unique_ptr<llvm::Module> Module,
        std::unique_ptr<llvm::LLVMContext> Context
    );

    /*
     * LLJIT manages the ORC ExecutionSession, JITDylibs, object linking layer,
     * IR compile layer, and JITLinkMemoryManager. Destroying LLJIT calls
     * ExecutionSession::endSession() before tearing down JIT memory.
     */
    std::unique_ptr<llvm::orc::LLJIT> JIT_;
};

} // namespace viper
