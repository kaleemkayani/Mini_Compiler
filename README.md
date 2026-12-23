# Mini Compiler

A four-rule compiler written in C++ for a Compiler Construction project. It shows the result of every compiler phase and then runs the program.

## Features

- Lexical analysis with a token table
- Recursive descent parsing with a top-down parse tree
- Semantic checks and a symbol table
- Three-address intermediate code
- Constant folding
- Assembly-like target code
- Clear error messages

## Language rules

| Rule | Format | Example |
|---|---|---|
| Declaration | `int name = expr;` | `int x = 5;` |
| Assignment | `name = expr;` | `x = x + 1;` |
| Print | `print expr;` | `print x;` |
| Condition | `if (expr > expr) statement` | `if (x > 3) print x;` |

The condition accepts `<` or `>`. Expressions support `+ - * /` and brackets.

## Grammar

```
program   -> statement*
statement -> int ID = expr ;
           | ID = expr ;
           | print expr ;
           | if ( expr relop expr ) statement
expr      -> term ((+ | -) term)*
term      -> factor ((* | /) factor)*
factor    -> NUM | ID | ( expr )
relop     -> < | >
```

## Build and run

Requires a C++11 (or newer) compiler.

```bash
g++ -std=c++11 mini_compiler.cpp -o compiler
./compiler        # Windows: compiler.exe
```

In Dev-C++, open `mini_compiler.cpp` and press **F11**.

Type your code line by line, then `run` to compile it, or `exit` to quit.

## Example

```
int x = 2 + 3 * 4;
if (x > 6) print x;
run
```

Output: `14`

Parse tree:

```
          _____Program_____
         /                 \
      __=___              _if__
     /      \            /     \
  int x     _+_         >     print
           /   \       / \      |
          2     *     x   6     x
               / \
              3   4
```

## Limitations

- Only the `int` type; division discards the remainder.
- No `else`, loops or `{ }` blocks.
- Negative numbers cannot be typed directly (use `0 - 5`).
- No overflow checking.
- Compilation stops at the first error.
