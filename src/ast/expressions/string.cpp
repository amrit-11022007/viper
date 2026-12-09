#include "viper/ast/expressions.h"

#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Type.h>

#include "viper/codegen/codegen_context.h"

namespace viper {

llvm::Value* StringExpressionAST::codegen(CodegenContext& ctx) {
    /*
     * IRBuilder::CreateGlobalString emits a private, null-terminated constant
     * byte array (`[N x i8]`) in the Module and returns an opaque `ptr` to its
     * first character.
     */
    return ctx.builder().CreateGlobalString(Value_, "str");
}

} // namespace viper
