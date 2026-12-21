# MiniLang

MiniLang is a small programming language with an Electron editor and a
TypeScript interpreter.

Install Node.js, then run:

```powershell
npm install
npm start
```

Open or edit a MiniLang program and use **実行** or F5 to run the current text.
Use **保存** or Ctrl+S to save. The output panel displays program output and errors.
The folder explorer opens files and excludes build and dependency directories.

Run `npm test` to check the interpreter, syntax highlighting, scrolling and editor
integration.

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
