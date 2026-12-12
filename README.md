# MiniLang

MiniLang is a small language implemented in Haskell. Its pipeline parses source code, compiles it to stack-machine bytecode, and runs that bytecode in a virtual machine.
The `while` parser and compiler are implemented in `src/Language/Control/While.hs`, with shared syntax and bytecode types in `src/Language/Minilang/Types.hs`.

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

The language supports integer and Boolean literals, variables, `let` declarations, assignment, `print`, `if`/`else`, `while`, arithmetic (`+`, `-`, `*`, `/`), comparisons (`==`, `!=`, `<`, `<=`, `>`, `>=`), Boolean operators (`&&`, `||`, `!`), and parentheses. Variables are program-wide, declarations must be unique, and assignments require a prior declaration. Division truncates toward zero.
