#include "viper/jit/jit.h"
#include "runtime/runtime.h"

#include <mutex>
#include <stdexcept>
#include <utility>

#include <llvm/ExecutionEngine/Orc/ThreadSafeModule.h>
#include <llvm/Support/TargetSelect.h>

namespace viper {

namespace {

std::once_flag gNativeTargetInitFlag;

/*
 * LLVM requires registering the host architecture's target description,
 * assembly printer, and assembly parser before LLJIT can emit native object
 * code in memory. Guarded by std::call_once for safe repeated ViperJIT creation.
 */
void initializeNativeTargetOnce() {
    std::call_once(gNativeTargetInitFlag, []() {
        llvm::InitializeNativeTarget();
        llvm::InitializeNativeTargetAsmPrinter();
        llvm::InitializeNativeTargetAsmParser();
    });
}

} // namespace

ViperJIT::ViperJIT() {
    initializeNativeTargetOnce();

    /*
     * LLJITBuilder detects the host target triple and CPU features by default
     * and configures the ProcessSymbols JITDylib with a
     * DynamicLibrarySearchGenerator so JIT'd code can resolve host C/math
     * symbols (e.g. `cos`, `sin`) declared via `extern`.
     */
    auto JIT = llvm::orc::LLJITBuilder().create();
    if (!JIT) {
        /* Consume the llvm::Error via llvm::toString before throwing; leaving an
         * Expected/Error unchecked triggers an LLVM assertion on destruction. */
        throw std::runtime_error(llvm::toString(JIT.takeError()));
    }
    JIT_ = std::move(*JIT);

    if (auto Err = registerRuntimeFunctions()) {
        throw std::runtime_error(llvm::toString(std::move(Err)));
    }
}

ViperJIT::~ViperJIT() = default;

llvm::Error ViperJIT::addModuleImpl(
    llvm::orc::ResourceTrackerSP RT,
    std::unique_ptr<llvm::Module> Module,
    std::unique_ptr<llvm::LLVMContext> Context
) {
    if (!JIT_) {
        return llvm::createStringError(
            llvm::inconvertibleErrorCode(), "JIT instance is not initialized");
    }
    if (!Module || !Context) {
        return llvm::createStringError(
            llvm::inconvertibleErrorCode(), "Cannot add null Module or LLVMContext to JIT");
    }

    /*
     * Align the IR Module's DataLayout and TargetTriple with the JIT's host
     * target before wrapping in a ThreadSafeModule, which pairs the Module with
     * a mutex-protected ThreadSafeContext so ORC tears down the Module before
     * its owning LLVMContext.
     */
    Module->setDataLayout(JIT_->getDataLayout());
    Module->setTargetTriple(JIT_->getTargetTriple());
    llvm::orc::ThreadSafeContext TSCtx(std::move(Context));
    llvm::orc::ThreadSafeModule TSM(std::move(Module), std::move(TSCtx));
    if (RT) {
        return JIT_->addIRModule(std::move(RT), std::move(TSM));
    }
    return JIT_->addIRModule(std::move(TSM));
}

llvm::Error ViperJIT::addModule(
    std::unique_ptr<llvm::Module> Module,
    std::unique_ptr<llvm::LLVMContext> Context
) {
    return addModuleImpl(nullptr, std::move(Module), std::move(Context));
}

llvm::Error ViperJIT::addModule(
    llvm::orc::ResourceTrackerSP RT,
    std::unique_ptr<llvm::Module> Module,
    std::unique_ptr<llvm::LLVMContext> Context
) {
    if (!RT) {
        return llvm::createStringError(
            llvm::inconvertibleErrorCode(), "ResourceTracker must not be null");
    }
    return addModuleImpl(std::move(RT), std::move(Module), std::move(Context));
}

llvm::Error ViperJIT::registerRuntimeFunctions() {
    auto& ES = JIT_->getExecutionSession();
    auto& JD = JIT_->getMainJITDylib();

    llvm::orc::MangleAndInterner Mangle(
        ES,
        JIT_->getDataLayout()
    );

    llvm::orc::SymbolMap Symbols;

    Symbols[Mangle("emit")] = {
        llvm::orc::ExecutorAddr::fromPtr(&viper_emit_number),
        llvm::JITSymbolFlags::Callable
    };

    Symbols[Mangle("__viper_emit_string")] = {
        llvm::orc::ExecutorAddr::fromPtr(&viper_emit_string),
        llvm::JITSymbolFlags::Callable
    };

    Symbols[Mangle("absorb")] = {
        llvm::orc::ExecutorAddr::fromPtr(&viper_absorb_number),
        llvm::JITSymbolFlags::Callable
    };

    Symbols[Mangle("__viper_absorb_string")] = {
        llvm::orc::ExecutorAddr::fromPtr(&viper_absorb_string),
        llvm::JITSymbolFlags::Callable
    };

    Symbols[Mangle("sqrt")] = {
        llvm::orc::ExecutorAddr::fromPtr(&viper_sqrt),
        llvm::JITSymbolFlags::Callable
    };

    Symbols[Mangle("sin")] = {
        llvm::orc::ExecutorAddr::fromPtr(&viper_sin),
        llvm::JITSymbolFlags::Callable
    };

    Symbols[Mangle("cos")] = {
        llvm::orc::ExecutorAddr::fromPtr(&viper_cos),
        llvm::JITSymbolFlags::Callable
    };

    Symbols[Mangle("pow")] = {
        llvm::orc::ExecutorAddr::fromPtr(&viper_pow),
        llvm::JITSymbolFlags::Callable
    };

    Symbols[Mangle("abs")] = {
        llvm::orc::ExecutorAddr::fromPtr(&viper_abs),
        llvm::JITSymbolFlags::Callable
    };

    return JD.define(llvm::orc::absoluteSymbols(
        std::move(Symbols)
    ));
}

llvm::orc::ResourceTrackerSP ViperJIT::createResourceTracker() {
    return JIT_->getMainJITDylib().createResourceTracker();
}

llvm::Expected<double> ViperJIT::evalModule(
    std::unique_ptr<llvm::Module> Module,
    std::unique_ptr<llvm::LLVMContext> Context,
    llvm::StringRef EntryPoint
) {
    if (!JIT_) {
        return llvm::createStringError(
            llvm::inconvertibleErrorCode(), "JIT instance is not initialized");
    }
    if (!Module || !Context) {
        return llvm::createStringError(
            llvm::inconvertibleErrorCode(), "Cannot evaluate null Module or LLVMContext");
    }

    /*
     * Bind the temporary module to a dedicated ResourceTracker so all compiled
     * code, memory allocations, and symbol entries (e.g. `__anon_expr`) are
     * reclaimed once execution completes—or if lookup/compilation fails.
     */
    llvm::orc::ResourceTrackerSP RT = createResourceTracker();
    if (auto Err = addModule(RT, std::move(Module), std::move(Context))) {
        return llvm::joinErrors(std::move(Err), RT->remove());
    }

    auto Symbol = JIT_->lookup(EntryPoint);
    if (!Symbol) {
        return llvm::joinErrors(Symbol.takeError(), RT->remove());
    }

    /* Cast the resolved in-process ExecutorAddr to a native C function pointer. */
    auto* Fn = Symbol->toPtr<double (*)()>();
    const double Result = Fn();

    if (auto RemoveErr = RT->remove()) {
        return RemoveErr;
    }
    return Result;
}

llvm::Expected<double> ViperJIT::runFunction(llvm::StringRef Name) {
    if (!JIT_) {
        return llvm::createStringError(
            llvm::inconvertibleErrorCode(), "JIT instance is not initialized");
    }

    /*
     * LLJIT::lookup mangles the unmangled IR symbol name for the target ABI,
     * triggers lazy compilation of the defining module and its dependencies,
     * and returns the resolved ExecutorAddr.
     */
    auto Symbol = JIT_->lookup(Name);
    if (!Symbol) {
        return Symbol.takeError();
    }

    auto* Fn = Symbol->toPtr<double (*)()>();
    return Fn();
}

llvm::Expected<double> ViperJIT::runMain() {
    return runFunction("main");
}

const llvm::DataLayout& ViperJIT::getDataLayout() const {
    return JIT_->getDataLayout();
}

const llvm::Triple& ViperJIT::getTargetTriple() const {
    return JIT_->getTargetTriple();
}

} // namespace viper
