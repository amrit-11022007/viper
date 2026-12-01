# Viper

Viper is an experimental programming language implemented in object-oriented C++17, inspired by the LLVM Kaleidoscope tutorial.

## Features

- **Class-based architecture**: Clean separation across `Lexer`, `Parser`, `ErrorLogger`, and the `ExpressionAST` / `PrototypeAST` / `FunctionAST` node hierarchy (no global mutable parser state).
- **Lexer**: Recognizes `function`, `extern`, identifiers, floating-point numbers, `#` line comments, and single-character tokens.
- **Recursive-descent & operator-precedence parser**: Supports parenthesized expressions, function calls, `extern` declarations, `function` definitions, top-level expressions, and binary operators (`<`, `+`, `-`, `*`).
- **Interactive REPL & file input**: Run interactively from a terminal (`ready> ` prompt), via stdin piping, or by passing a source file path.

## Project Structure

```text
viper/
├── CMakeLists.txt
├── LICENSE
├── README.md
├── include/
│   ├── ast.h        # AST node classes
│   ├── lexer.h      # Lexer class
│   ├── parser.h     # Parser class
│   ├── token.h      # Token enum
│   └── utils.h      # ErrorLogger class
├── src/
│   ├── lexer.cpp
│   ├── main.cpp     # CLI / REPL entry point
│   ├── parser.cpp
│   └── utils.cpp
└── tests/
    └── test_viper.cpp
```

## Building

Requires a C++17 compiler and CMake 3.16+.

```bash
cmake -B build
cmake --build build
```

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
Parsed an extern
ready> function compute(a b) a + sin(b) * 2;
Parsed a function definition.
ready> compute(1, 2);
Parsed a top-level expression
```

### From a File or Pipe

```bash
./build/viper path/to/program.vp
# or
printf "function add(x y) x + y;\nadd(3, 4);\n" | ./build/viper
```

## License

This project is licensed under the GNU General Public License v3.0 or later — see the [LICENSE](LICENSE) file for details.
