#include "viper/codegen/constant_eval.h"

#include <cmath>

#include "viper/ast/expressions.h"
#include "viper/lexer/token.h"

namespace viper {

bool evaluateConstantExpression(const ExpressionAST& expression, double& value) {
    if (const auto* number = dynamic_cast<const NumberExpressionAST*>(&expression)) {
        value = number->getVal();
        return true;
    }

    if (const auto* unary = dynamic_cast<const UnaryExpressionAST*>(&expression)) {
        double operand = 0.0;
        if (!evaluateConstantExpression(*unary->getOperandConst(), operand)) {
            return false;
        }
        if (unary->getOp() == '!') {
            value = (operand == 0.0) ? 1.0 : 0.0;
            return true;
        }
        return false;
    }

    /*
     * Logical operators short-circuit at compile time just as they do in
     * generated IR, evaluating the RHS only when the LHS does not decide it.
     */
    if (const auto* logical = dynamic_cast<const LogicalExpressionAST*>(&expression)) {
        double lhs = 0.0;
        if (!evaluateConstantExpression(*logical->getLHSRaw(), lhs)) {
            return false;
        }
        if (logical->getOp() == token_logical_and) {
            if (lhs == 0.0) {
                value = 0.0;
                return true;
            }
            double rhs = 0.0;
            if (!evaluateConstantExpression(*logical->getRHSRaw(), rhs)) {
                return false;
            }
            value = (rhs != 0.0) ? 1.0 : 0.0;
            return true;
        }
        if (logical->getOp() == token_logical_or) {
            if (lhs != 0.0) {
                value = 1.0;
                return true;
            }
            double rhs = 0.0;
            if (!evaluateConstantExpression(*logical->getRHSRaw(), rhs)) {
                return false;
            }
            value = (rhs != 0.0) ? 1.0 : 0.0;
            return true;
        }
        return false;
    }

    const auto* binary = dynamic_cast<const BinaryExpressionAST*>(&expression);
    if (!binary) {
        return false;
    }

    double lhs = 0.0;
    double rhs = 0.0;
    if (!evaluateConstantExpression(*binary->getLHSRaw(), lhs) ||
        !evaluateConstantExpression(*binary->getRHSRaw(), rhs)) {
        return false;
    }

    switch (binary->getOp()) {
        case '+':
            value = lhs + rhs;
            return true;
        case '-':
            value = lhs - rhs;
            return true;
        case '*':
            value = lhs * rhs;
            return true;
        case '/':
            value = lhs / rhs;
            return true;
        case '%':
            value = std::fmod(lhs, rhs);
            return true;
        case '<':
            value = (std::isnan(lhs) || std::isnan(rhs) || lhs < rhs) ? 1.0 : 0.0;
            return true;
        case '>':
            value = (lhs > rhs) ? 1.0 : 0.0;
            return true;
        case token_less_equal:
            value = (lhs <= rhs) ? 1.0 : 0.0;
            return true;
        case token_greater_equal:
            value = (lhs >= rhs) ? 1.0 : 0.0;
            return true;
        case token_equal:
            value = (lhs == rhs) ? 1.0 : 0.0;
            return true;
        case token_not_equal:
            value = (lhs != rhs) ? 1.0 : 0.0;
            return true;
        default:
            return false;
    }
}

} // namespace viper
