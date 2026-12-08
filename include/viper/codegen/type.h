#pragma once

#include "viper/types/type.h"
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Type.h>

namespace llvm {
class Value;
}

namespace viper {
llvm::Type* getLLVMType(Type type, llvm::LLVMContext& context); 
Type getValueType(llvm::Value* value);
}