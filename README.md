# Viper

Viper is an experimental programming language implemented in object-oriented C++17 with LLVM IR code generation, inspired by the LLVM Kaleidoscope tutorial.

## Features

- **Class-based architecture**: Clean separation across `Lexer`, `Parser`, `CodegenContext`, `ErrorLogger`, and the `ExpressionAST` / `PrototypeAST` / `FunctionAST` node hierarchy (no global mutable compiler or LLVM state).
- **Lexer**: Recognizes `function`, `extern`, identifiers (`[a-zA-Z_][a-zA-Z0-9_]*`), floating-point numbers, `#` line comments, and single-character tokens.
- **Recursive-descent & operator-precedence parser**: Supports parenthesized expressions, function calls, `extern` declarations, `function` definitions, top-level expressions, and binary operators (`<`, `+`, `-`, `*`, `/`).
- **LLVM IR code generation**: Lowers AST nodes into verified LLVM IR (`double`-typed functions, arithmetic/comparison instructions, function calls, and `extern` declarations) via `LLVMContext`, `Module`, and `IRBuilder`.
- **Interactive REPL & file input**: Run interactively from a terminal (`ready> ` prompt), via stdin piping, or by passing a source file path.

## Project Structure

```text
viper/
├── CMakeLists.txt
├── LICENSE
├── README.md
├── include/
│   └── viper/
│       ├── lexer/
│       │   ├── lexer.h
│       │   └── token.h
│       ├── parser/
│       │   └── parser.h
│       ├── ast/
│       │   ├── expression.h
│       │   ├── statement.h
│       │   ├── expressions.h
│       │   ├── statements.h
│       │   ├── prototype.h
│       │   └── function.h
│       ├── codegen/
│       │   ├── codegen_context.h
│       │   ├── scope_guard.h
│       │   └── constant_eval.h
│       └── utils/
│           └── error_logger.h
├── src/
│   ├── main.cpp            # CLI / REPL entry point
│   ├── lexer/
│   │   └── lexer.cpp
│   ├── parser/
│   │   └── parser.cpp
│   ├── ast/
│   │   ├── expressions/
│   │   ├── statements/
│   │   └── functions/
│   ├── codegen/
│   │   ├── codegen_context.cpp
│   │   ├── scope_guard.cpp
│   │   └── constant_eval.cpp
│   └── utils/
│       └── error_logger.cpp
└── tests/
    ├── lexer/
    │   └── test_lexer.cpp
    ├── parser/
    │   └── test_parser.cpp
    └── codegen/
        └── test_codegen.cpp
```

## Prerequisites

- A C++17 compiler (GCC or Clang)
- CMake 3.16+
- LLVM development headers and libraries (with `LLVMConfig.cmake` discoverable by CMake)

## Building

```bash
cmake -B build
cmake --build build
```

If LLVM is installed in a non-standard prefix, pass `-DCMAKE_PREFIX_PATH=/path/to/llvm` to `cmake -B build`.

## Running Tests

```bash
ctest --test-dir build --output-on-failure
```

## Usage

### Interactive REPL

```bash
./build/viper
```

Example session:

```text
ready> extern sin(x);
Read extern:
declare double @sin(double)

ready> function compute(a b) a + sin(b) * 2;
Read function definition:
define double @compute(double %a, double %b) {
entry:
  %calltmp = call double @sin(double %b)
  %multmp = fmul double %calltmp, 2.000000e+00
  %addtmp = fadd double %a, %multmp
  ret double %addtmp
}

ready> compute(1, 2);
Read top-level expression:
define double @__anon_expr() {
entry:
  %calltmp = call double @compute(double 1.000000e+00, double 2.000000e+00)
  ret double %calltmp
}
```

### From a File or Pipe

```bash
./build/viper path/to/program.vp
# or
printf "function add(x y) x + y;\nadd(3, 4);\n" | ./build/viper
```

## License

This project is licensed under the GNU General Public License v3.0 or later — see the [LICENSE](LICENSE) file for details.
