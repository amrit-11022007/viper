#include "viper/ast/statements.h"

#include <utility>

#include "viper/ast/expression.h"
#include "viper/codegen/codegen_context.h"

namespace viper {

ExpressionStatementAST::ExpressionStatementAST(
    std::unique_ptr<ExpressionAST> Expression)
    : Expression_(std::move(Expression)) {}

ExpressionStatementAST::~ExpressionStatementAST() = default;

bool ExpressionStatementAST::codegen(CodegenContext& ctx) {
    return Expression_->codegen(ctx) != nullptr;
}

} // namespace viper
