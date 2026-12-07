#include "viper/codegen/scope_guard.h"

#include <utility>

#include "viper/codegen/codegen_context.h"

namespace viper {

ScopeGuard::ScopeGuard(CodegenContext& ctx)
    : namedValues_(ctx.namedValues()), saved_(ctx.namedValues()) {}

ScopeGuard::~ScopeGuard() {
    namedValues_ = std::move(saved_);
}

} // namespace viper
