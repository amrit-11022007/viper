#pragma once

namespace viper {

/*
 * Compile-time value kinds supported by Viper's type checker and IR emitter.
 */
enum class TypeKind {
    Double, /* 64-bit IEEE floating-point number */
    String  /* Null-terminated byte string represented as an opaque LLVM ptr */
};

/*
 * Lightweight value-type descriptor attached to variables and expressions.
 */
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

} // namespace viper
