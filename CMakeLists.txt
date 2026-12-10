cmake_minimum_required(VERSION 3.16)

project(viper
    VERSION 0.2.0
    DESCRIPTION "The Viper programming language"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Locate the installed LLVM CMake package (e.g. /usr/lib/cmake/llvm).
find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION} (${LLVM_DIR})")

separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND ${LLVM_DEFINITIONS})

if(LLVM_LINK_LLVM_DYLIB)
    set(VIPER_LLVM_LIBS LLVM)
else()
    llvm_map_components_to_libnames(VIPER_LLVM_LIBS core support orcjit native)
endif()

add_library(viper_lib STATIC
    include/runtime/io.cpp
    include/runtime/math.cpp
    src/lexer/lexer.cpp
    src/parser/parser.cpp
    src/ast/expressions/number.cpp
    src/ast/expressions/string.cpp
    src/ast/expressions/variable.cpp
    src/ast/expressions/binary.cpp
    src/ast/expressions/unary.cpp
    src/ast/expressions/logical.cpp
    src/ast/expressions/call.cpp
    src/ast/statements/block.cpp
    src/ast/statements/expression.cpp
    src/ast/statements/declaration.cpp
    src/ast/statements/assignment.cpp
    src/ast/statements/return.cpp
    src/ast/statements/conditional.cpp
    src/ast/statements/loop.cpp
    src/ast/functions/prototype.cpp
    src/ast/functions/function.cpp
    src/codegen/codegen_context.cpp
    src/codegen/scope_guard.cpp
    src/codegen/constant_eval.cpp
    src/codegen/type.cpp
    src/jit/jit.cpp
    src/utils/error_logger.cpp
)

target_include_directories(viper_lib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Mark LLVM headers as SYSTEM so project warning flags don't trigger inside LLVM headers.
target_include_directories(viper_lib
    SYSTEM PUBLIC
        ${LLVM_INCLUDE_DIRS}
)

target_compile_definitions(viper_lib
    PUBLIC
        ${LLVM_DEFINITIONS_LIST}
)

target_link_libraries(viper_lib
    PUBLIC
        ${VIPER_LLVM_LIBS}
)

if(UNIX AND NOT APPLE)
    target_link_libraries(viper_lib PUBLIC m)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(viper_lib PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(viper
    src/main.cpp
)

target_link_libraries(viper PRIVATE viper_lib)
set_target_properties(viper PROPERTIES ENABLE_EXPORTS ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(viper PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()

function(viper_add_test_executable target_name source_file)
    add_executable(${target_name} ${source_file})
    target_link_libraries(${target_name} PRIVATE viper_lib)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${target_name} COMMAND ${target_name})
endfunction()

viper_add_test_executable(viper_lexer_tests tests/lexer/test_lexer.cpp)
viper_add_test_executable(viper_parser_tests tests/parser/test_parser.cpp)
viper_add_test_executable(viper_codegen_tests tests/codegen/test_codegen.cpp)
viper_add_test_executable(viper_jit_tests tests/jit/test_jit.cpp)
viper_add_test_executable(viper_runtime_tests tests/runtime/test_io.cpp)
viper_add_test_executable(viper_math_runtime_tests tests/runtime/test_math.cpp)
