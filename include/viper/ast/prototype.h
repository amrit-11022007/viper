#pragma once

#include <string>
#include <vector>

namespace llvm {
class Function;
} // namespace llvm

namespace viper {

class CodegenContext;

/*
 * Function signature (name + parameter names), used by both `extern`
 * declarations and `fn` definitions.
 */
class PrototypeAST {
public:
    PrototypeAST(const std::string& Name, std::vector<std::string> Args);
    ~PrototypeAST();

    const std::string& getName() const { return Name_; }
    const std::vector<std::string>& getArgs() const { return Args_; }

    /* Declares (or validates an existing) llvm::Function in ctx.module(). */
    llvm::Function* codegen(CodegenContext& ctx);

private:
    std::string Name_;
    std::vector<std::string> Args_;
};

} // namespace viper
