#pragma once

namespace viper {

class CodegenContext;

/*
 * Abstract base class for all statement AST nodes (assignments, returns,
 * declarations, control flow, and blocks).
 */
class StatementAST {
public:
    virtual ~StatementAST() = default;

    /* Emits LLVM IR for this statement; returns true on success or false on error. */
    virtual bool codegen(CodegenContext& ctx) = 0;
};

} // namespace viper
