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

## Windows editor

The WPF editor requires the .NET 11 SDK, GHC, and Cabal on PATH. From this
directory, start it with:

```text
dotnet run --project editor\src\MiniLang.Editor
```

Enter or open MiniLang code, then click **Run MiniLang** or press **F5**. The
current editor text, including unsaved changes, is sent to `cabal run minilang`,
and its output appears in the output panel. Syntax colors are based on the
match rules in `highlight/syntaxes/minilang/mini.tmLanguage.json`, shared with the VS
Code extension. The editor currently supports that file's match and capture
rules; TextMate begin/end or include rules are not supported.

Run the editor's grammar checks with:

```text
dotnet run --project editor\test\MiniLang.Editor.Tests
```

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

### Integer arrays

Import `Array` at the start of the program to use array declarations, indexing, assignment, or `len`. Imports must precede all statements; the semicolon after an import is optional. Currently `Array` is the only supported module, and importing it more than once is allowed.

`Array<int>` stores integers. Indexing starts at zero, and `len` returns the number of elements:

```text
import "Array";
Array<int> arr = [5, 3, 1, 2, 4];
print(arr[1]);
for (int i = 0; i < len(arr); i = i + 1) {
    print(arr[i]);
}
```

The first `print` outputs `3`; the loop then prints all five elements. Array elements can also be updated with `arr[0] = 10;`. A non-integer or out-of-range index causes a runtime error.

### Strings

Import `String` to use string literals, `strlen`, `strcmp`, and `strcat`:

```text
import "String";
string text = "hello";
print(strlen(text));
print(strcmp(text, "world"));
print(strcat(text, " world"));
```

`strlen` returns the number of UTF-8 bytes before the first NUL, not the number of characters. `strcmp` compares the UTF-8 strings up to the first NUL and returns `-1`, `0`, or `1` for less-than, equal, or greater-than. `strcat` returns a new string containing both arguments, including any embedded NUL characters. These functions require string arguments; incorrect argument types cause a runtime error. String literals support `\"`, `\\`, `\n`, `\r`, `\t`, and `\0` escapes. Like `int`, `string` is an alias for `let` and does not enforce a variable's type.

Malformed `while` headers or missing body braces are reported as `Syntax error: invalid while statement`.