#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Value.h>

namespace viper {

class ErrorLogger;

// Owns the core LLVM state needed to emit IR for a Viper compilation unit.
// Replaces global LLVM pointers so each Parser/compilation runs isolated.
class CodegenContext {
public:
    explicit CodegenContext(ErrorLogger& logger,
                            const std::string& moduleName = "viper jit");

    // Returns the LLVMContext that owns all types, constants, and uniqued IR objects.
    llvm::LLVMContext& context() { return *context_; }

    // Returns the LLVM Module holding all generated functions and extern declarations.
    llvm::Module& module() { return *module_; }

    // Returns the IRBuilder cursor used to insert instructions into BasicBlocks.
    llvm::IRBuilder<>& builder() { return *builder_; }

    // Symbol table mapping parameter/variable names in the current function to their SSA Value*.
    std::map<std::string, llvm::Value*>& namedValues() { return namedValues_; }

    ErrorLogger& logger() { return logger_; }

    // Serializes the entire LLVM Module into human-readable LLVM IR text.
    std::string dumpIR() const;

private:
    ErrorLogger& logger_;
    // Declaration order matters: Module and IRBuilder hold references to LLVMContext,
    // so context_ must be declared first to be destroyed last.
    std::unique_ptr<llvm::LLVMContext> context_;
    std::unique_ptr<llvm::Module> module_;
    std::unique_ptr<llvm::IRBuilder<>> builder_;
    std::map<std::string, llvm::Value*> namedValues_;
};

// Abstract base class for all expression AST nodes.
class ExpressionAST {
public:
    virtual ~ExpressionAST() = default;

    // Emits LLVM IR for this expression and returns the resulting SSA llvm::Value*.
    virtual llvm::Value* codegen(CodegenContext& ctx) = 0;
};

// Numeric literal node (all numbers in Viper are IEEE 64-bit doubles).
class NumberExpressionAST : public ExpressionAST {
    double val_;

public:
    explicit NumberExpressionAST(double val) : val_(val) {}
    double getVal() const { return val_; }
    llvm::Value* codegen(CodegenContext& ctx) override;
};

// Variable reference node (e.g. a function parameter inside its body).
class VariableExpressionAST : public ExpressionAST {
    std::string Name_;

public:
    explicit VariableExpressionAST(const std::string& Name) : Name_(Name) {}
    const std::string& getName() const { return Name_; }
    llvm::Value* codegen(CodegenContext& ctx) override;
};

// Binary operator node (e.g. a + b, a < b).
class BinaryExpressionAST : public ExpressionAST {
    char Op_;
    std::unique_ptr<ExpressionAST> LHS_;
    std::unique_ptr<ExpressionAST> RHS_;

public:
    BinaryExpressionAST(char Op,
                        std::unique_ptr<ExpressionAST> LHS,
                        std::unique_ptr<ExpressionAST> RHS)
        : Op_(Op), LHS_(std::move(LHS)), RHS_(std::move(RHS)) {}

    const std::unique_ptr<ExpressionAST>& getLHS() const { return LHS_; }
    ExpressionAST* getLHSRaw() const { return LHS_.get(); }
    const std::unique_ptr<ExpressionAST>& getRHS() const { return RHS_; }
    ExpressionAST* getRHSRaw() const { return RHS_.get(); }
    char getOp() const { return Op_; }
    llvm::Value* codegen(CodegenContext& ctx) override;
};

// Function call node (e.g. sin(x)).
class CallExpressionAST : public ExpressionAST {
    std::string Callee_;
    std::vector<std::unique_ptr<ExpressionAST>> Args_;

public:
    CallExpressionAST(const std::string& Callee,
                      std::vector<std::unique_ptr<ExpressionAST>> Args)
        : Callee_(Callee), Args_(std::move(Args)) {}

    const std::string& getCallee() const { return Callee_; }
    const std::vector<std::unique_ptr<ExpressionAST>>& getArgs() const { return Args_; }
    llvm::Value* codegen(CodegenContext& ctx) override;
};

// Function signature (name + parameter names), used by both `extern` and `function`.
class PrototypeAST {
    std::string Name_;
    std::vector<std::string> Args_;

public:
    PrototypeAST(const std::string& Name, std::vector<std::string> Args)
        : Name_(Name), Args_(std::move(Args)) {}

    const std::string& getName() const { return Name_; }
    const std::vector<std::string>& getArgs() const { return Args_; }

    // Declares (or validates an existing) llvm::Function in ctx.module().
    llvm::Function* codegen(CodegenContext& ctx);
};

// Complete function definition (prototype + single-expression body).
class FunctionAST {
    std::unique_ptr<PrototypeAST> Proto_;
    std::unique_ptr<ExpressionAST> Body_;

public:
    FunctionAST(std::unique_ptr<PrototypeAST> Proto,
                std::unique_ptr<ExpressionAST> Body)
        : Proto_(std::move(Proto)), Body_(std::move(Body)) {}

    PrototypeAST* getProto() const { return Proto_.get(); }
    const PrototypeAST* getProtoConst() const { return Proto_.get(); }
    ExpressionAST* getBodyRaw() const { return Body_.get(); }
    const ExpressionAST* getBodyConst() const { return Body_.get(); }

    // Emits the entry BasicBlock, generates the body IR, returns, and verifies the Function.
    llvm::Function* codegen(CodegenContext& ctx);
};

} // namespace viper
