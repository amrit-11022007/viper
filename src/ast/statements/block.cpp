#include "viper/ast/statements.h"

#include <utility>

#include "viper/codegen/codegen_context.h"
#include "viper/codegen/scope_guard.h"
#include "viper/utils/error_logger.h"

namespace viper {

BlockAST::BlockAST(std::vector<std::unique_ptr<StatementAST>> Statements)
    : Statements_(std::move(Statements)) {}

BlockAST::~BlockAST() = default;

bool BlockAST::codegen(CodegenContext& ctx) {
    ScopeGuard blockScope(ctx);
    for (const auto& Statement : Statements_) {
        /*
         * Every LLVM BasicBlock must end with at most one terminator instruction
         * (`ret`, `br`, etc.), so any statement emitted after a `return` in the
         * same block is unreachable.
         */
        if (ctx.builder().GetInsertBlock()->hasTerminator()) {
            ctx.logger().reportError("Unreachable statement after return");
            return false;
        }
        if (!Statement->codegen(ctx)) {
            return false;
        }
    }
    return true;
}

} // namespace viper
