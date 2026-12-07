#pragma once

namespace viper {

class ExpressionAST;

/*
 * Evaluates a constant expression AST at compile time (used for global variable
 * initializers). Returns true and writes the result to `value` on success, or
 * false if the expression references non-constant values or unsupported nodes.
 */
bool evaluateConstantExpression(const ExpressionAST& expression, double& value);

} // namespace viper
