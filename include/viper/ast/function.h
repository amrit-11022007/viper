#pragma once

#include <memory>

namespace llvm {
class Function;
} // namespace llvm

namespace viper {

class BlockAST;
class CodegenContext;
class PrototypeAST;

/*
 * Complete function definition pairing a PrototypeAST signature with a BlockAST body.
 */
class FunctionAST {
public:
    FunctionAST(std::unique_ptr<PrototypeAST> Proto,
                std::unique_ptr<BlockAST> Body);
    ~FunctionAST();

    PrototypeAST* getProto() const { return Proto_.get(); }
    const PrototypeAST* getProtoConst() const { return Proto_.get(); }
    BlockAST* getBodyRaw() const { return Body_.get(); }
    const BlockAST* getBodyConst() const { return Body_.get(); }

    /*
     * Emits the entry BasicBlock, generates the body IR, ensures a valid
     * terminator, and verifies the resulting llvm::Function.
     */
    llvm::Function* codegen(CodegenContext& ctx);

private:
    std::unique_ptr<PrototypeAST> Proto_;
    std::unique_ptr<BlockAST> Body_;
};

} // namespace viper
