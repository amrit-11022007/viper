#pragma once

#include <memory>
#include <string>
#include <vector>

#include "viper/ast/statement.h"

namespace viper {

class CodegenContext;
class ExpressionAST;

/*
 * Expression statement node (e.g. `emit("ready");`).
 */
class ExpressionStatementAST : public StatementAST {
public:
    explicit ExpressionStatementAST(std::unique_ptr<ExpressionAST> Expression);
    ~ExpressionStatementAST() override;

    const ExpressionAST* getExpressionConst() const { return Expression_.get(); }
    bool codegen(CodegenContext& ctx) override;

private:
    std::unique_ptr<ExpressionAST> Expression_;
};

/*
 * Variable assignment statement node (e.g. `x = expr;`).
 */
class AssignmentStatementAST : public StatementAST {
public:
    AssignmentStatementAST(std::string Name, std::unique_ptr<ExpressionAST> Value);
    ~AssignmentStatementAST() override;

    const std::string& getName() const { return Name_; }
    const ExpressionAST* getValueConst() const { return Value_.get(); }
    bool codegen(CodegenContext& ctx) override;

private:
    std::string Name_;
    std::unique_ptr<ExpressionAST> Value_;
};

/*
 * Variable declaration statement node (e.g. `var x = expr;`), supporting both
 * local stack-allocated variables and constant-initialized globals.
 */
class VariableDeclarationAST : public StatementAST {
public:
    VariableDeclarationAST(std::string Name, std::unique_ptr<ExpressionAST> Initializer);
    ~VariableDeclarationAST() override;

    const std::string& getName() const { return Name_; }
    bool codegen(CodegenContext& ctx) override;
    bool codegenGlobal(CodegenContext& ctx);

private:
    std::string Name_;
    std::unique_ptr<ExpressionAST> Initializer_;
};

/*
 * Return statement node (e.g. `return expr;`).
 */
class ReturnStatementAST : public StatementAST {
public:
    explicit ReturnStatementAST(std::unique_ptr<ExpressionAST> Value);
    ~ReturnStatementAST() override;

    const ExpressionAST* getValueConst() const { return Value_.get(); }
    bool codegen(CodegenContext& ctx) override;

private:
    std::unique_ptr<ExpressionAST> Value_;
};

/*
 * Conditional statement node (e.g. `if (cond) { ... } else { ... }`).
 */
class IfStatementAST : public StatementAST {
public:
    IfStatementAST(std::unique_ptr<ExpressionAST> Condition,
                   std::unique_ptr<StatementAST> Then,
                   std::unique_ptr<StatementAST> Else = nullptr);
    ~IfStatementAST() override;

    const ExpressionAST* getConditionConst() const { return Condition_.get(); }
    const StatementAST* getThenConst() const { return Then_.get(); }
    const StatementAST* getElseConst() const { return Else_.get(); }
    bool codegen(CodegenContext& ctx) override;

private:
    std::unique_ptr<ExpressionAST> Condition_;
    std::unique_ptr<StatementAST> Then_;
    std::unique_ptr<StatementAST> Else_;
};

/*
 * While Loop statement node.
 */
class WhileStatementAST : public StatementAST {
public:
    WhileStatementAST(std::unique_ptr<ExpressionAST> Condition,
                      std::unique_ptr<StatementAST> Body);
    ~WhileStatementAST() override;

    const ExpressionAST* getConditionConst() const { return Condition_.get(); }
    const StatementAST* getBodyConst() const { return Body_.get(); }
    bool codegen(CodegenContext& ctx) override;

private:
    std::unique_ptr<ExpressionAST> Condition_;
    std::unique_ptr<StatementAST> Body_;
};

/*
 * Do-while loop statement node (e.g. `do { ... } while (cond);`).
 */
class DoWhileStatementAST : public StatementAST {
public:
    DoWhileStatementAST(std::unique_ptr<StatementAST> Body,
                        std::unique_ptr<ExpressionAST> Condition);
    ~DoWhileStatementAST() override;

    const StatementAST* getBodyConst() const { return Body_.get(); }
    const ExpressionAST* getConditionConst() const { return Condition_.get(); }
    bool codegen(CodegenContext& ctx) override;

private:
    std::unique_ptr<StatementAST> Body_;
    std::unique_ptr<ExpressionAST> Condition_;
};

/*
 * For loop statement node (e.g. `for (var i = 0; i < 10; i = i + 1) { ... }`).
 */
class ForStatementAST : public StatementAST {
public:
    ForStatementAST(std::unique_ptr<StatementAST> Init,
                    std::unique_ptr<ExpressionAST> Condition,
                    std::unique_ptr<StatementAST> Step,
                    std::unique_ptr<StatementAST> Body);
    ~ForStatementAST() override;

    const StatementAST* getInitConst() const { return Init_.get(); }
    const ExpressionAST* getConditionConst() const { return Condition_.get(); }
    const StatementAST* getStepConst() const { return Step_.get(); }
    const StatementAST* getBodyConst() const { return Body_.get(); }
    bool codegen(CodegenContext& ctx) override;

private:
    std::unique_ptr<StatementAST> Init_;
    std::unique_ptr<ExpressionAST> Condition_;
    std::unique_ptr<StatementAST> Step_;
    std::unique_ptr<StatementAST> Body_;
};

/*
 * Block statement node holding an ordered sequence of statements (e.g. a function body).
 */
class BlockAST : public StatementAST {
public:
    explicit BlockAST(std::vector<std::unique_ptr<StatementAST>> Statements);
    ~BlockAST() override;

    const std::vector<std::unique_ptr<StatementAST>>& getStatements() const {
        return Statements_;
    }
    bool codegen(CodegenContext& ctx) override;

private:
    std::vector<std::unique_ptr<StatementAST>> Statements_;
};

} // namespace viper
