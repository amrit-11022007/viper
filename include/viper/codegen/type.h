#pragma once

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Type.h>

#include "viper/types/type.h"

namespace llvm {
class Value;
} // namespace llvm

namespace viper {

/* Maps a Viper Type to the corresponding LLVM IR llvm::Type* owned by context. */
llvm::Type* getLLVMType(Type type, llvm::LLVMContext& context);

/* Infers a Viper Type from an emitted LLVM SSA llvm::Value*'s IR type. */
Type getValueType(llvm::Value* value);

} // namespace viper
