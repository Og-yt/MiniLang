# MiniLang

MiniLang is a small programming language with an Electron editor and a
C interpreter.

Install Node.js and Clang, then run:

```ps1
npm install
npm start
```

The build compiles the C executable into `node_modules\.cache\minilang`.
Set `CC` to the compiler executable if it is not named `clang`. The editor
starts the C executable once per program. The executable must remain available
when running the editor or interpreter. `strlen` counts UTF-8 bytes up to the
first zero byte.

## Project layout

| Path | Responsibility |
| --- | --- |
| `app/src` | Electron main/preload, renderer, interpreter bridge, and design generator (TypeScript) |
| `app/assets` | Editor HTML/CSS and syntax-highlighting grammar |
| `dist/app` | Generated JavaScript and copied app assets; ignored by Git |
| `src/frontend/c` | C frontend used by the CLI and runtime |
| `src/frontend/prototype` | Separate arena-backed parser prototype |
| `src/frontend/asm/aarch64` | AArch64 assembly experiments and implementations |
| `src/driver` | Native build and app-asset copy scripts |
| `src/runtime` | C interpreter runtime |
| `std/array` | Array allocation, index validation, and length operations |
| `std/string` | String primitives and UTF-8 string operations |
| `tests` | App, CLI, lexer, and parser tests |
| `examples`, `docs`, `tools` | Sample programs, grammar, and source-generation utilities |

Editor execution limits each program to 30 seconds, 16 MiB of UTF-8 source,
1 MiB of formatted output, and 128 MiB of managed C memory (source buffer,
parser allocations and runtime values). Runtime integers are signed 64-bit;
out-of-range values and arithmetic overflow are errors. Runtime expression
and statement nesting is limited to 256. These limits and the
separate process are not an OS sandbox, and the memory limit does not cover
the operating system, C library, or Electron process.

## C parser

The C parser reads UTF-8 MiniLang source from standard input and writes a JSON
AST. Build and run it on Windows with Clang:

```ps1
npm run build
cmd /c "node_modules\.cache\minilang\codegen.exe --parse < examples\factorial.mini"
node tests\cli\parser.cjs node_modules\.cache\minilang\codegen.exe
```

The CLI frontend is in `src\frontend\c`; `src\driver` contains the CLI build
and asset-copy scripts, and `src\runtime` contains the interpreter runtime.
The native build includes debug symbols.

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

Class nodes contain a `struct` node for fields followed by `method` nodes.
Each field has a `type` child, and each method has a `function` child. A
`private` child marks a private field or method; its absence means public.
`methodCall` nodes contain the receiver followed by the arguments.

Unicode identifier tables are generated using the Unicode version recorded in
`src\frontend\c\unicode_categories.h`. Regenerate them with
`node tools\generate-unicode.cjs` when changing the supported Unicode version.

Without `--parse`, the existing JSON-expression-to-assembly mode is unchanged.
The AST format is not connected to that generator. The separate `--run` mode
interprets MiniLang and emits a JSON value stream for the editor; invoking it
directly does not apply the editor's 30-second timeout.

The proposal-grammar parser is implemented separately in `src/frontend/prototype`.
`ml_parser_parse` consumes a token array terminated by `TOKEN_EOF` and builds
an arena-backed AST; it is not yet connected to the CLI lexer or runtime.
`npm run test:lexer` compares the AArch64 assembly tokenizer against the C
lexer; `npm run test:parser` runs focused C parser tests.

Open or edit a MiniLang program and use **実行** or F5 to run the current text.
Use **保存** or Ctrl+S to save. The output panel displays program output and errors.
The folder explorer opens files and excludes build and dependency directories.

## Architecture design documents

The editor can also turn a MiniLang architecture description into a Markdown
document. Use **設計書を生成** to validate the current text and choose where to
save the result. This description is a separate MiniLang source form; it is not
an executable program.

```text
design "MiniLang Editor" {
    module "Renderer" {
        responsibility "編集画面と実行結果の表示を担当する";
        depends_on "Main";
    }

    module "Main" {
        responsibility "ウィンドウ、ファイル操作、ネイティブ実行を管理する";
    }
}
```

Each module needs exactly one non-empty `responsibility`. Add zero or more
`depends_on` entries; every dependency must name a declared module. Module
names must be unique, and self-dependencies are rejected. The generated
document contains a module/responsibility/dependency table. See
[`examples/architecture.mini`](examples/architecture.mini).

Run `npm test` to check the interpreter, design-document generation, syntax
highlighting, scrolling and editor integration.

Syntax highlighting rules are stored by category in
`app/assets/highlight/syntaxes/minilang/*.json`. `mini.tmLanguage.json` provides the
grammar metadata and the Electron application merges the fragment files at
startup.

## Language

MiniLang supports integer and Boolean values, variables, declarations and
assignment, `print`, `if`/`else`, `while`, and `for` loops. Integer arrays
(`Array<int>`) and string functions require their respective imports:
`import "Array";` and `import "String";`.

```swift
let count = 3;
while (count > 0) {
    print(count);
    count = count - 1;
}
```

Functions are values with typed parameters and a typed return value:

```swift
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
The C implementations for Array and String runtime operations are in
`std/array` and `std/string`, respectively.

Struct types can be declared with `typedef struct`. Fields support `int`,
`double`, `bool`, and `string`; initialize fields in declaration order, then
read or assign them with member access. Printing a struct displays its type
name and field values.

```cpp
typedef struct {
    int x;
    int y;
} Point;

Point origin = {0, 0};
Point point = {3, 4};
point.y = point.x + point.y;

print(origin);
print(point.x);
print(point);
```

Save and run [`examples/struct.mini`](examples/struct.mini) in the editor, or
pass it to `codegen.exe --run`.

Classes use an `initialize` block to declare instance fields. Each field starts
at its type's default value (`0`, `0.0`, `false`, or the empty string). Create
an instance with `ClassName()` and read or update fields with `.`. Assigning a
class instance to another variable shares the same instance.
Fields in an `initialize` block directly inside the class remain public for
compatibility. Use `public { ... }` and `private { ... }` to group field
initializers and methods. Private members are accessible only from methods of
the same class; access is checked at runtime. Printing an instance displays
only its public fields.
Methods use the existing function syntax and access their instance via `this`.
Method parameters and return values follow the same type rules as functions.

```cpp
class MainClass {
    private {
        initialize {
            int a;
        }
    }
    
    public {
        initialize {
            bool active;
        }

        let set = func (int: value) -> int {
            this.a = value;

            return this.a;
        };

        let get = func () -> int {
            return this.a;
        };
    }
}

MainClass first = MainClass();
MainClass second = first;
second.set(42);
print(first.get()); // prints 42
print(first);       // displays only active
```

`protected` and inheritance are not supported.

See [`examples/class.mini`](examples/class.mini) for a runnable example.
