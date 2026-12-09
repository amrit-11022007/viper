#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "viper/ast/expression.h"

namespace llvm {
class Value;
} // namespace llvm

namespace viper {

class CodegenContext;

/*
 * Numeric literal node (all numbers in Viper are IEEE 64-bit doubles).
 */
class NumberExpressionAST : public ExpressionAST {
public:
    explicit NumberExpressionAST(double val);
    ~NumberExpressionAST() override;

    double getVal() const { return val_; }
    llvm::Value* codegen(CodegenContext& ctx) override;

private:
    double val_;
};

/*
 * String literal node (lowered to an opaque LLVM `ptr` to global constant bytes).
 */
class StringExpressionAST : public ExpressionAST {
public:
    explicit StringExpressionAST(std::string Value) : Value_(std::move(Value)) {}
    ~StringExpressionAST() override = default;
    const std::string& getValue() const { return Value_; }
    llvm::Value* codegen(CodegenContext& ctx) override;
private:
    std::string Value_;
};

/*
 * Variable reference node (e.g. a parameter, local variable, or global).
 */
class VariableExpressionAST : public ExpressionAST {
public:
    explicit VariableExpressionAST(const std::string& Name);
    ~VariableExpressionAST() override;

    const std::string& getName() const { return Name_; }
    llvm::Value* codegen(CodegenContext& ctx) override;

private:
    std::string Name_;
};

/*
 * Binary operator node (e.g. a + b, a < b).
 */
class BinaryExpressionAST : public ExpressionAST {
public:
    BinaryExpressionAST(int Op,
                        std::unique_ptr<ExpressionAST> LHS,
                        std::unique_ptr<ExpressionAST> RHS);
    ~BinaryExpressionAST() override;

    const std::unique_ptr<ExpressionAST>& getLHS() const { return LHS_; }
    ExpressionAST* getLHSRaw() const { return LHS_.get(); }
    const std::unique_ptr<ExpressionAST>& getRHS() const { return RHS_; }
    ExpressionAST* getRHSRaw() const { return RHS_.get(); }
    int getOp() const { return Op_; }
    llvm::Value* codegen(CodegenContext& ctx) override;

private:
    int Op_;
    std::unique_ptr<ExpressionAST> LHS_;
    std::unique_ptr<ExpressionAST> RHS_;
};

/*
 * Unary operator node (e.g. !x).
 */
class UnaryExpressionAST : public ExpressionAST {
public:
    UnaryExpressionAST(int Op, std::unique_ptr<ExpressionAST> Operand);
    ~UnaryExpressionAST() override;

    int getOp() const { return Op_; }
    const ExpressionAST* getOperandConst() const { return Operand_.get(); }
    llvm::Value* codegen(CodegenContext& ctx) override;

private:
    int Op_;
    std::unique_ptr<ExpressionAST> Operand_;
};

/*
 * Short-circuiting logical operator node (e.g. a && b, a || b).
 */
class LogicalExpressionAST : public ExpressionAST {
public:
    LogicalExpressionAST(int Op,
                         std::unique_ptr<ExpressionAST> LHS,
                         std::unique_ptr<ExpressionAST> RHS);
    ~LogicalExpressionAST() override;

    int getOp() const { return Op_; }
    const ExpressionAST* getLHSRaw() const { return LHS_.get(); }
    const ExpressionAST* getRHSRaw() const { return RHS_.get(); }
    llvm::Value* codegen(CodegenContext& ctx) override;

private:
    int Op_;
    std::unique_ptr<ExpressionAST> LHS_;
    std::unique_ptr<ExpressionAST> RHS_;
};

/*
 * Function call node (e.g. sin(x)).
 */
class CallExpressionAST : public ExpressionAST {
public:
    CallExpressionAST(const std::string& Callee,
                      std::vector<std::unique_ptr<ExpressionAST>> Args);
    ~CallExpressionAST() override;

    const std::string& getCallee() const { return Callee_; }
    const std::vector<std::unique_ptr<ExpressionAST>>& getArgs() const { return Args_; }
    llvm::Value* codegen(CodegenContext& ctx) override;

private:
    std::string Callee_;
    std::vector<std::unique_ptr<ExpressionAST>> Args_;
};

} // namespace viper
