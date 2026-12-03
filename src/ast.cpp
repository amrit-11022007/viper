#include "ast.h"
#include "utils.h"

#include <llvm/ADT/APFloat.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/raw_ostream.h>

#include <cmath>

namespace viper {

namespace {

bool evaluateConstantExpression(const ExpressionAST& expression, double& value) {
    if (const auto* number = dynamic_cast<const NumberExpressionAST*>(&expression)) {
        value = number->getVal();
        return true;
    }

    const auto* binary = dynamic_cast<const BinaryExpressionAST*>(&expression);
    if (!binary) {
        return false;
    }

    double lhs;
    double rhs;
    if (!evaluateConstantExpression(*binary->getLHSRaw(), lhs) ||
        !evaluateConstantExpression(*binary->getRHSRaw(), rhs)) {
        return false;
    }

    switch (binary->getOp()) {
        case '+':
            value = lhs + rhs;
            return true;
        case '-':
            value = lhs - rhs;
            return true;
        case '*':
            value = lhs * rhs;
            return true;
        case '/':
            value = lhs / rhs;
            return true;
        case '<':
            value = std::isnan(lhs) || std::isnan(rhs) || lhs < rhs ? 1.0 : 0.0;
            return true;
        default:
            return false;
    }
}

} // namespace

CodegenContext::CodegenContext(ErrorLogger& logger, const std::string& moduleName)
    : logger_(logger),
      // LLVMContext owns the core "global" data of LLVM's infrastructure (types, constants).
      context_(std::make_unique<llvm::LLVMContext>()),
      // Module is the top-level container for all IR functions, globals, and symbol tables.
      module_(std::make_unique<llvm::Module>(moduleName, *context_)),
      // IRBuilder tracks the current insertion point (BasicBlock + position) and provides
      // factory methods for creating LLVM instructions.
      builder_(std::make_unique<llvm::IRBuilder<>>(*context_)) {}

std::string CodegenContext::dumpIR() const {
    std::string ir;
    llvm::raw_string_ostream os(ir);
    // Module::print writes textual LLVM IR assembly for every function/extern in the module.
    module_->print(os, nullptr);
    return ir;
}

llvm::Value* NumberExpressionAST::codegen(CodegenContext& ctx) {
    // Numeric constants in LLVM IR are represented by ConstantFP, which wraps an APFloat
    // (Arbitrary Precision Float). Constants are uniqued and owned by LLVMContext.
    return llvm::ConstantFP::get(ctx.context(), llvm::APFloat(val_));
}

llvm::Value* VariableExpressionAST::codegen(CodegenContext& ctx) {
    // Look up the variable's stack slot (`alloca`) in the current function's symbol table.
    auto it = ctx.namedValues().find(Name_);
    if (it != ctx.namedValues().end()) {
        return ctx.builder().CreateLoad(
            llvm::Type::getDoubleTy(ctx.context()),
            it->second,
            Name_.c_str());
    }

    if (llvm::GlobalVariable* global = ctx.module().getGlobalVariable(Name_)) {
        return ctx.builder().CreateLoad(
            llvm::Type::getDoubleTy(ctx.context()),
            global,
            Name_.c_str());
    }

    std::string msg = "Unknown variable name: " + Name_;
    return ctx.logger().logErrorV(msg.c_str());
}

llvm::Value* BinaryExpressionAST::codegen(CodegenContext& ctx) {
    // Recursively emit IR for both operands before emitting the binary instruction.
    llvm::Value* L = LHS_->codegen(ctx);
    llvm::Value* R = RHS_->codegen(ctx);
    if (!L || !R) {
        return nullptr;
    }

    // The trailing name hints ("addtmp", etc.) are optional SSA register names in the
    // generated IR; LLVM automatically appends numeric suffixes if a name repeats.
    // Note: if both L and R are ConstantFP, IRBuilder automatically constant-folds the
    // operation at IR construction time instead of emitting an instruction.
    switch (Op_) {
        case '+':
            return ctx.builder().CreateFAdd(L, R, "addtmp");
        case '-':
            return ctx.builder().CreateFSub(L, R, "subtmp");
        case '*':
            return ctx.builder().CreateFMul(L, R, "multmp");
        case '/':
            return ctx.builder().CreateFDiv(L, R, "divtmp");
        case '<': {
            // FCmpULT performs an unordered less-than comparison on doubles and returns a
            // 1-bit integer (i1). "Unordered" means it also evaluates true if either side is NaN.
            L = ctx.builder().CreateFCmpULT(L, R, "cmptmp");
            // Because Viper has only one runtime type (64-bit double), convert the i1 boolean
            // into 0.0 or 1.0 using an unsigned integer-to-floating-point cast (uitofp).
            return ctx.builder().CreateUIToFP(
                L, llvm::Type::getDoubleTy(ctx.context()), "booltmp");
        }
        default: {
            std::string msg = std::string("Invalid binary operator: ") + Op_;
            return ctx.logger().logErrorV(msg.c_str());
        }
    }
}

llvm::Value* CallExpressionAST::codegen(CodegenContext& ctx) {
    // Look up the callee by name in the Module's symbol table (covers both `extern`
    // declarations and previously defined `function`s in this module).
    llvm::Function* CalleeF = ctx.module().getFunction(Callee_);
    if (!CalleeF) {
        std::string msg = "Unknown function referenced: " + Callee_;
        return ctx.logger().logErrorV(msg.c_str());
    }

    // Verify argument arity before emitting the call instruction so LLVM IR stays well-typed.
    if (CalleeF->arg_size() != Args_.size()) {
        std::string msg = "Incorrect number of arguments passed to function: " + Callee_;
        return ctx.logger().logErrorV(msg.c_str());
    }

    // Codegen each argument expression in order and collect their SSA Value* results.
    std::vector<llvm::Value*> ArgsV;
    ArgsV.reserve(Args_.size());
    for (const auto& Arg : Args_) {
        llvm::Value* ArgV = Arg->codegen(ctx);
        if (!ArgV) {
            return nullptr;
        }
        ArgsV.push_back(ArgV);
    }

    // Emit the `call` instruction targeting CalleeF with the evaluated argument values.
    return ctx.builder().CreateCall(CalleeF, ArgsV, "calltmp");
}

bool AssignmentStatementAST::codegen(CodegenContext& ctx) {
    // Evaluate the right-hand side expression before updating or allocating storage.
    llvm::Value* value = Value_->codegen(ctx);
    if (!value) {
        return false;
    }

    // Prefer a local slot, then an existing global; otherwise create a new local.
    auto& namedValues = ctx.namedValues();
    auto it = namedValues.find(Name_);
    if (it != namedValues.end()) {
        ctx.builder().CreateStore(value, it->second);
        return true;
    }

    if (llvm::GlobalVariable* global = ctx.module().getGlobalVariable(Name_)) {
        ctx.builder().CreateStore(value, global);
        return true;
    }

    llvm::AllocaInst* storage = ctx.builder().CreateAlloca(
        llvm::Type::getDoubleTy(ctx.context()),
        nullptr,
        Name_);
    ctx.builder().CreateStore(value, storage);
    namedValues[Name_] = storage;
    return true;
}

bool VariableDeclarationAST::codegen(CodegenContext& ctx) {
    auto& namedValues = ctx.namedValues();
    if (namedValues.find(Name_) != namedValues.end()) {
        std::string msg = "Variable '" + Name_ + "' is already declared";
        ctx.logger().logError(msg.c_str());
        return false;
    }

    llvm::Value* value = Initializer_->codegen(ctx);
    if (!value) {
        return false;
    }

    llvm::AllocaInst* storage = ctx.builder().CreateAlloca(
        llvm::Type::getDoubleTy(ctx.context()),
        nullptr,
        Name_);
    ctx.builder().CreateStore(value, storage);
    namedValues[Name_] = storage;
    return true;
}

bool VariableDeclarationAST::codegenGlobal(CodegenContext& ctx) {
    if (ctx.module().getNamedValue(Name_)) {
        std::string msg = "Variable '" + Name_ + "' is already declared";
        ctx.logger().logError(msg.c_str());
        return false;
    }

    double value;
    if (!evaluateConstantExpression(*Initializer_, value)) {
        ctx.logger().logError("Global variable initializer must be a constant expression");
        return false;
    }

    auto* initializer = llvm::ConstantFP::get(ctx.context(), llvm::APFloat(value));
    new llvm::GlobalVariable(
        ctx.module(),
        llvm::Type::getDoubleTy(ctx.context()),
        false,
        llvm::GlobalValue::ExternalLinkage,
        initializer,
        Name_);
    return true;
}

bool ReturnStatementAST::codegen(CodegenContext& ctx) {
    // Evaluate the return expression and terminate the current BasicBlock with `ret`.
    llvm::Value* value = Value_->codegen(ctx);
    if (!value) {
        return false;
    }
    ctx.builder().CreateRet(value);
    return true;
}

bool BlockAST::codegen(CodegenContext& ctx) {
    for (const auto& Statement : Statements_) {
        // Every LLVM BasicBlock must end with at most one terminator instruction (`ret`, `br`,
        // etc.), so any statement emitted after a `return` in the same block is unreachable.
        if (ctx.builder().GetInsertBlock()->hasTerminator()) {
            ctx.logger().logError("Unreachable statement after return");
            return false;
        }
        if (!Statement->codegen(ctx)) {
            return false;
        }
    }
    return true;
}

llvm::Function* PrototypeAST::codegen(CodegenContext& ctx) {
    // Reuse an existing declaration if this prototype was already declared, ensuring the
    // parameter count matches so we do not emit duplicate renamed symbols.
    if (llvm::Function* Existing = ctx.module().getFunction(Name_)) {
        if (Existing->arg_size() != Args_.size()) {
            std::string msg = "Function '" + Name_ + "' redeclared with different number of args";
            return ctx.logger().logErrorFn(msg.c_str());
        }
        // If this was an `extern` declaration (empty body), sync its parameter names.
        if (Existing->empty()) {
            unsigned Idx = 0;
            for (auto& Arg : Existing->args()) {
                Arg.setName(Args_[Idx++]);
            }
        }
        return Existing;
    }

    // Create a vector of N LLVM `double` types, one for each parameter in the prototype.
    std::vector<llvm::Type*> Doubles(Args_.size(), llvm::Type::getDoubleTy(ctx.context()));

    // Build a FunctionType that takes N doubles and returns a single double (isVarArg = false).
    llvm::FunctionType* FT = llvm::FunctionType::get(
        llvm::Type::getDoubleTy(ctx.context()), Doubles, false);

    // Create the IR Function inside ctx.module(). ExternalLinkage means the symbol is visible
    // outside this module and can also resolve to external C/library functions (e.g. `sin`).
    llvm::Function* F = llvm::Function::Create(
        FT, llvm::Function::ExternalLinkage, Name_, &ctx.module());

    // Attach the source parameter names to LLVM's Argument objects for readable IR and
    // so FunctionAST::codegen() can populate NamedValues using those names.
    unsigned Idx = 0;
    for (auto& Arg : F->args()) {
        Arg.setName(Args_[Idx++]);
    }

    return F;
}

llvm::Function* FunctionAST::codegen(CodegenContext& ctx) {
    // First, check for an existing declaration from a prior `extern`, or create a new one.
    llvm::Function* TheFunction = Proto_->codegen(ctx);
    if (!TheFunction) return nullptr;

    // Reject redefinition if the function already has basic blocks (i.e. a body).
    if (!TheFunction->empty()) {
        ctx.logger().logErrorFn("Function cannot be redefined.");
        return nullptr;
    }

    // If reusing an earlier `extern` declaration, verify arity and sync parameter names
    // to the definition's names so body variable lookups match.
    if (TheFunction->arg_size() != Proto_->getArgs().size()) {
        return ctx.logger().logErrorFn(
            "Function definition does not match prior extern argument count.");
    }
    unsigned Idx = 0;
    for (auto& Arg : TheFunction->args()) {
        Arg.setName(Proto_->getArgs()[Idx++]);
    }

    // Create an "entry" BasicBlock appended to TheFunction and point IRBuilder at it so
    // subsequent Create* calls append instructions into this block.
    llvm::BasicBlock* BB = llvm::BasicBlock::Create(ctx.context(), "entry", TheFunction);
    ctx.builder().SetInsertPoint(BB);

    // Populate the per-function symbol table with stack-allocated storage (`alloca`) for each
    // parameter so parameters and local variables are accessed uniformly and can be reassigned.
    ctx.namedValues().clear();
    for (auto& arg : TheFunction->args()) {
        std::string name = std::string(arg.getName());
        llvm::AllocaInst* storage = ctx.builder().CreateAlloca(
            llvm::Type::getDoubleTy(ctx.context()),
            nullptr,
            name
        );
        ctx.builder().CreateStore(&arg, storage);
        ctx.namedValues()[name] = storage;
    }

    // Emit IR for the function body block; clean up the incomplete function on error.
    if (!Body_->codegen(ctx)) {
        TheFunction->eraseFromParent();
        ctx.namedValues().clear();
        return nullptr;
    }

    // Every LLVM BasicBlock must end with a terminator; emit an implicit `ret double 0.0`
    // if the body block did not end with an explicit `return` statement.
    if (!ctx.builder().GetInsertBlock()->hasTerminator()) {
        ctx.builder().CreateRet(llvm::ConstantFP::get(ctx.context(), llvm::APFloat(0.0)));
    }

    // Run LLVM's structural IR verifier (checks SSA dominance, types, terminators).
    // Note: verifyFunction returns `true` if an error was found.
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
