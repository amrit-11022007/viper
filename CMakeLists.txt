cmake_minimum_required(VERSION 3.16)

project(viper
    VERSION 0.1.0
    DESCRIPTION "The Viper programming language"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(viper_lib STATIC
    src/lexer.cpp
    src/parser.cpp
    src/utils.cpp
)

target_include_directories(viper_lib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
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
