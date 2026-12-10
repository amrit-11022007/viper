# Viper

Viper is an experimental programming language implemented in object-oriented C++17 with LLVM IR code generation, inspired by the LLVM Kaleidoscope tutorial.

## Features

- **Class-based architecture**: Clean separation across `Lexer`, `Parser`, `CodegenContext`, `ScopeGuard`, `ErrorLogger`, `Type`, and the `ExpressionAST` / `StatementAST` / `PrototypeAST` / `FunctionAST` node hierarchy (no global mutable compiler or LLVM state).
- **Types (`double` and `string`)**:
  - `double`: 64-bit IEEE floating-point numbers (default numeric type, function parameter/return type, and condition/logical/arithmetic operand type).
  - `string`: Double-quoted string literals (`"..."` with `\n`, `\t`, `\r`, `\\`, `\"` escape sequences) lowered to LLVM pointers (`ptr`) referencing null-terminated global string data.
  - Variables (`var x = ...;` or local assignments) infer their type from their initializer or first assignment and enforce type consistency on reassignment.
- **Lexer**: Recognizes keywords (`fn`, `extern`, `return`, `var`, `if`, `else`, `while`, `do`, `for`), identifiers (`[a-zA-Z_][a-zA-Z0-9_]*`), floating-point numbers, string literals, `#` line comments, comparison/logical operators (`<=`, `>=`, `==`, `!=`, `&&`, `||`), and single-character tokens.
- **Recursive-descent & operator-precedence parser**: Supports `fn` definitions with `{ ... }` blocks, `extern` declarations, global and local `var` declarations, assignments, `return`, `if`/`else`, `while`, `do`-`while`, and `for` loops, parenthesized expressions, function calls, top-level expressions, unary `!`, and binary operators (`*`, `/`, `%`, `+`, `-`, `<`, `>`, `<=`, `>=`, `==`, `!=`, `&&`, `||`). See [grammar.ebnf](grammar.ebnf) for the full EBNF specification.
- **LLVM IR code generation**: Lowers AST nodes into verified LLVM IR (`double` and `ptr` storage, short-circuiting logical operations, control-flow CFGs, globals, and `extern` declarations) via `LLVMContext`, `Module`, and `IRBuilder`.
- **LLVM ORC JIT execution**: Compiles generated modules into native machine code for interactive expressions, functions, globals, `extern` calls, and `main()` entry points. Temporary expression modules are unloaded after evaluation.
- **Interactive REPL & file input**: Run interactively from a terminal (`ready> ` prompt), via stdin piping, or by passing a source file path.

## Project Structure

```text
viper/
├── CMakeLists.txt
├── LICENSE
├── README.md
├── grammar.ebnf
├── include/
│   └── viper/
│       ├── lexer/
│       │   ├── lexer.h
│       │   └── token.h
│       ├── parser/
│       │   └── parser.h
│       ├── types/
│       │   └── type.h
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
│       │   ├── constant_eval.h
│       │   └── type.h
│       └── utils/
│           └── error_logger.h
├── src/
│   ├── main.cpp            # CLI / REPL entry point
│   ├── lexer/
│   │   └── lexer.cpp
│   ├── parser/
│   │   └── parser.cpp
│   ├── ast/
│   │   ├── expressions/    # binary, call, logical, number, string, unary, variable
│   │   ├── statements/     # assignment, block, conditional, declaration, loop, return
│   │   └── functions/      # function, prototype
│   ├── codegen/
│   │   ├── codegen_context.cpp
│   │   ├── scope_guard.cpp
│   │   ├── constant_eval.cpp
│   │   └── type.cpp
│   ├── jit/
│   │   └── jit.cpp
│   └── utils/
│       └── error_logger.cpp
└── tests/
    ├── lexer/
    │   └── test_lexer.cpp
    ├── parser/
    │   └── test_parser.cpp
    ├── codegen/
    │   └── test_codegen.cpp
    └── jit/
        └── test_jit.cpp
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

### Built-in runtime functions

The runtime provides `sqrt`, `sin`, `cos`, `pow`, and `abs` for numeric values.
Use `emit(value)` to print a number or string. Use `absorb(prompt)` to read a
number, or `absorb(prompt, "string")` to read a line of text.

```text
fn main() {
    emit("Enter a number:");
    var value = absorb("number?");
    emit(value);
    return value;
}
```

### Interactive REPL

```bash
./build/viper
```

Example session:

```text
ready> extern sin(x);
Read extern:
declare double @sin(double)

ready> var greeting = "hello";
Read variable declaration:
@greeting = global ptr @greeting.str
ready> fn compute(a, b) { var msg = greeting; return a + sin(b) * 2; }
Read function definition:
define double @compute(double %a, double %b) {
entry:
  %msg = alloca ptr, align 8
  %b2 = alloca double, align 8
  %a1 = alloca double, align 8
  store double %a, ptr %a1, align 8
  store double %b, ptr %b2, align 8
  %greeting = load ptr, ptr @greeting, align 8
  store ptr %greeting, ptr %msg, align 8
  %a3 = load double, ptr %a1, align 8
  %b4 = load double, ptr %b2, align 8
  %calltmp = call double @sin(double %b4)
  %multmp = fmul double %calltmp, 2.000000e+00
  %addtmp = fadd double %a3, %multmp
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
printf "fn add(x, y) { return x + y; }\nadd(3, 4);\n" | ./build/viper
```

Top-level expressions are compiled and executed immediately:

```text
2 + 3 * 4;
Evaluated to 14
```

A source file may define a zero-argument `main()` function instead of a top-level expression. Viper will run it automatically:

```text
fn main() {
    return 40 + 2;
}
```

```bash
./build/viper program.vp
# Evaluated to 42
```

Run `./build/viper --help` to see the command-line usage.

## License

This project is licensed under the GNU General Public License v3.0 or later — see the [LICENSE](LICENSE) file for details.
