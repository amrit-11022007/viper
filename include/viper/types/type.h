#pragma once

namespace viper {
enum class TypeKind {
    Double, String
};

struct Type {
    TypeKind Kind;
    static Type getDouble() {
        return {TypeKind::Double};
    }
    static Type getString() {
        return {TypeKind::String};
    }
    bool operator==(const Type& Other) const {
        return Kind == Other.Kind;
    }
    bool operator!=(const Type& Other) const {
        return !(*this == Other);
    }
};
}