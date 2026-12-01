#pragma once

#include <memory>
#include <string>
#include <vector>

namespace viper {

// Base class for all expression nodes.
class ExpressionAST {
public:
    virtual ~ExpressionAST() = default;
};

// Expression class for numeric literals like "1.0".
class NumberExpressionAST : public ExpressionAST {
    double val_;

public:
    explicit NumberExpressionAST(double val) : val_(val) {}
    double getVal() const { return val_; }
};

// Expression class for referencing a variable, like "a".
class VariableExpressionAST : public ExpressionAST {
    std::string Name_;

public:
    explicit VariableExpressionAST(const std::string& Name) : Name_(Name) {}
    const std::string& getName() const { return Name_; }
};

// Expression class for a binary operator.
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
};

// Expression class for function calls.
class CallExpressionAST : public ExpressionAST {
    std::string Callee_;
    std::vector<std::unique_ptr<ExpressionAST>> Args_;

public:
    CallExpressionAST(const std::string& Callee,
                      std::vector<std::unique_ptr<ExpressionAST>> Args)
        : Callee_(Callee), Args_(std::move(Args)) {}

    const std::string& getCallee() const { return Callee_; }
    const std::vector<std::unique_ptr<ExpressionAST>>& getArgs() const { return Args_; }
};

// Represents the "prototype" for a function (name and argument names).
class PrototypeAST {
    std::string Name_;
    std::vector<std::string> Args_;

public:
    PrototypeAST(const std::string& Name, std::vector<std::string> Args)
        : Name_(Name), Args_(std::move(Args)) {}

    const std::string& getName() const { return Name_; }
    const std::vector<std::string>& getArgs() const { return Args_; }
};

// Represents a function definition itself.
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
};

} // namespace viper
