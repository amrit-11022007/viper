#pragma once

#include <map>
#include <string>

#include "viper/codegen/codegen_context.h"

namespace llvm {
class AllocaInst;
} // namespace llvm

namespace viper {

class CodegenContext;

/*
 * RAII guard that snapshots CodegenContext::namedValues() upon entering a
 * lexical block or control-flow branch and restores it on exit so inner
 * declarations cannot leak into outer scopes.
 */
class ScopeGuard {
public:
    explicit ScopeGuard(CodegenContext& ctx);
    ~ScopeGuard();

    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;

private:
    std::map<std::string, VariableInfo>& namedValues_;
    std::map<std::string, VariableInfo> saved_;
};

} // namespace viper
