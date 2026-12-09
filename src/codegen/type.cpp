#include "viper/codegen/type.h"

#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Value.h>

namespace viper {

llvm::Type* getLLVMType(Type type, llvm::LLVMContext& context) {
    switch (type.Kind) {
        case TypeKind::Double:
            /* Returns the uniqued 64-bit IEEE float type (`double`) in context. */
            return llvm::Type::getDoubleTy(context);
        case TypeKind::String:
            /* Modern LLVM uses opaque pointers (`ptr`, addrspace 0) via PointerType::getUnqual. */
            return llvm::PointerType::getUnqual(context);
    }
    return nullptr;
}

Type getValueType(llvm::Value* value) {
    if (!value) {
        return Type::getDouble();
    }
    /* Inspect the LLVM Value's IR type using Type::isDoubleTy() / isPointerTy(). */
    if (value->getType()->isDoubleTy()) {
        return Type::getDouble();
    }
    if (value->getType()->isPointerTy()) {
        return Type::getString();
    }
    return Type::getDouble();
}

} // namespace viper
