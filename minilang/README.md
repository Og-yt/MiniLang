# MiniLang Editor

Electron and TypeScript editor for the MiniLang interpreter in `minilang`.

Install Node.js, GHC and Cabal, and make sure `cabal` is available on PATH.
Then run:

```powershell
npm install
npm start
```

Open or edit a MiniLang program and use **実行** or F5 to run the current text.
Use **保存** or Ctrl+S to save. The first run may take longer while Cabal builds
the interpreter. The output panel displays build messages, program output and errors.
The folder explorer opens files and excludes build and dependency directories.

Run the interpreter's own tests with:

```powershell
cd minilang
cabal test
```

MiniLang syntax highlighting uses the grammar shared with the VS Code extension.
The WPF editor's language selector is not yet available.
Run `npm test` to check highlighting, scrolling and interpreter integration.
