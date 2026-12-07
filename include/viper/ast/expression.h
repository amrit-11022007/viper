#pragma once

namespace llvm {
class Value;
} // namespace llvm

namespace viper {

class CodegenContext;

/*
 * Abstract base class for all expression AST nodes.
 */
class ExpressionAST {
public:
    virtual ~ExpressionAST() = default;

    /* Emits LLVM IR for this expression and returns the resulting SSA llvm::Value*. */
    virtual llvm::Value* codegen(CodegenContext& ctx) = 0;
};

} // namespace viper
