# MiniLang

MiniLang is a small language implemented in Haskell. Its pipeline parses source code, compiles it to stack-machine bytecode, and runs that bytecode in a virtual machine.
The `while` and `for` parsers and compilers are implemented in `src/Language/Control/While.hs` and `src/Language/Control/For.hs`, with shared syntax and bytecode types in `src/Language/Minilang/Types.hs`.
The virtual machine stores bytecode in an array for constant-time instruction access, including loop jumps. Variables are assigned slots at compile time and stored in an array, while declaration checks remain at runtime.

## Build and run

From this directory:

```text
cabal run minilang -- examples/factorial.mini
cabal test
```

The executable also reads source code from standard input when no file name is given.

## Language

```text
let count = 5;
let result = 1;
while (count > 1) {
    result = result * count;
    count = count - 1;
}
if (result == 120) {
    print(result);
} else {
    print(false);
}
```

The language supports integer and Boolean literals, variables, `let` and `int` declarations, assignment, `print`, `if`/`else`, `while`, `for`, arithmetic (`+`, `-`, `*`, `/`), comparisons (`==`, `!=`, `<`, `<=`, `>`, `>=`), Boolean operators (`&&`, `||`, `!`), and parentheses. `int` is an alias for `let` for integer declarations. A `for` loop has the form `for (int i = 0; i < 3; i = i + 1) { print(i); }`; initialization, condition, and update are required. Variables are program-wide, including variables declared in `for` headers; declarations must be unique, and assignments require a prior declaration. Division truncates toward zero.

Malformed `while` headers or missing body braces are reported as `Syntax error: invalid while statement`.
