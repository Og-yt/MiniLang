# MiniLang

MiniLang is a small programming language with an Electron editor and a
TypeScript interpreter.

Install Node.js, then run:

```powershell
npm install
npm start
```

## C parser

The C parser reads UTF-8 MiniLang source from standard input and writes a JSON
AST. Build and run it on Windows with Clang:

```powershell
clang -std=c11 -Wall -Wextra compiler\codegen.c compiler\minilang.c compiler\mini-function.c -o compiler\codegen.exe
cmd /c "compiler\codegen.exe --parse < examples\factorial.mini"
node test\parser.cjs compiler\codegen.exe
```

Each AST node has a `kind`, a `children` array and, when applicable, a string
`value`. Integer values are decimal source text, so they are not restricted to
a C integer's range. String values contain decoded escape sequences. A program
contains imports followed by statements. An `if` has condition, then-block and
else-block children; a `while` has condition and body; a `for` has initializer,
condition, update and body. Binary expressions have left and right children.
Parsing does not check imports, variable definitions or runtime types.
Nested statements, expressions and unary operators have a combined parsing
depth limit of 256; exceeding it reports an error instead of exhausting the
native stack.

Function expressions produce a `function` node with `parameters`, return
`type`, and `block` children. Parameter nodes have the parameter name as
their value and a `type` child. Calls have kind `call`, the callee name as
their value, and argument children; `return` nodes contain the returned
expression.

Unicode identifier tables are generated using the Unicode version recorded in
`compiler\unicode_categories.h`. Regenerate them with
`node compiler\generate-unicode.cjs` when changing the supported Unicode version.

Without `--parse`, the existing JSON-expression-to-assembly mode is unchanged.
The new AST format is not yet connected to that generator, and this parser does
not generate machine code or an executable.

Open or edit a MiniLang program and use **実行** or F5 to run the current text.
Use **保存** or Ctrl+S to save. The output panel displays program output and errors.
The folder explorer opens files and excludes build and dependency directories.

Run `npm test` to check the interpreter, syntax highlighting, scrolling and editor
integration.

Syntax highlighting rules are stored by category in
`highlight/syntaxes/minilang/*.json`. `mini.tmLanguage.json` provides the
grammar metadata and the Electron application merges the fragment files at
startup.

## Language

MiniLang supports integer and Boolean values, variables, declarations and
assignment, `print`, `if`/`else`, `while`, and `for` loops. Integer arrays
(`Array<int>`) and string functions require their respective imports:
`import "Array";` and `import "String";`.

```text
let count = 3;
while (count > 0) {
    print(count);
    count = count - 1;
}
```

Functions are values with typed parameters and a typed return value:

```text
let add = func (int: a, int: b) -> int {
    return a + b;
};
print(add(1, 2));
```

Function parameter and return types are `int`, `double`, or `string`.
Decimal literals such as `1.5` are `double`; `int` and `double` are distinct
and are not implicitly converted. Calls check argument count and types, and
must reach a `return` of the declared type. Function calls have isolated
variable environments: parameters and local variables are available, but
variables and functions outside the call are not. String literals and string
operations still require `import "String";`.
