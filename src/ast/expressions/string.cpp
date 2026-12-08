#include "viper/ast/expressions.h"

#include "viper/codegen/codegen_context.h"

#include <llvm/IR/Type.h>
#include <llvm/IR/IRBuilder.h>

namespace viper {

llvm::Value* StringExpressionAST::codegen(CodegenContext& ctx) {
    return ctx.builder().CreateGlobalString(Value_, "str");
}

}