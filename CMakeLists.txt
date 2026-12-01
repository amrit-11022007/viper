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
    llvm_map_components_to_libnames(VIPER_LLVM_LIBS core support)
endif()

add_library(viper_lib STATIC
    src/ast.cpp
    src/lexer.cpp
    src/parser.cpp
    src/utils.cpp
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

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(viper_lib PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(viper
    src/main.cpp
)

target_link_libraries(viper PRIVATE viper_lib)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(viper PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()

add_executable(viper_tests
    tests/test_viper.cpp
)

target_link_libraries(viper_tests PRIVATE viper_lib)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(viper_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME viper_tests COMMAND viper_tests)
