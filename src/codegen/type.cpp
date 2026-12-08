#include "viper/codegen/type.h"
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Value.h>

namespace viper {
llvm::Type* getLLVMType(Type type, llvm::LLVMContext& context) {
    switch (type.Kind) {
        case TypeKind::Double:
            return llvm::Type::getDoubleTy(context);
        case TypeKind::String:
            return llvm::PointerType::getUnqual(context);
    }
    return nullptr;
}

Type getValueType(llvm::Value* value) {
    if (!value) {
        return Type::getDouble();
    }
    if (value->getType()->isDoubleTy()) {
        return Type::getDouble();
    }
    if (value->getType()->isPointerTy()) {
        return Type::getString();
    }
    return Type::getDouble();
}
}