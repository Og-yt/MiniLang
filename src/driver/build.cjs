const { spawnSync } = require("node:child_process");
const fs = require("node:fs");
const path = require("node:path");

const root = path.join(__dirname, "..", "..");
const cFrontend = path.join(root, "src", "frontend", "c");
const runtime = path.join(root, "src", "runtime");
const stdArray = path.join(root, "std", "array");
const stdString = path.join(root, "std", "string");
const outputDirectory = path.join(root, "node_modules", ".cache", "minilang");
fs.mkdirSync(outputDirectory, { recursive: true });

const executable = path.join(outputDirectory, process.platform === "win32" ? "codegen.exe" : "codegen");
const compiler = process.env.CC || "clang";
const result = spawnSync(compiler, [
    "-std=c11", "-Wall", "-Wextra", "-g",
    `-I${cFrontend}`,
    `-I${runtime}`,
    `-I${stdArray}`,
    `-I${stdString}`,
    path.join(__dirname, "codegen.c"),
    path.join(cFrontend, "minilang.c"),
    path.join(cFrontend, "parser-core.c"),
    path.join(cFrontend, "lexer.c"),
    path.join(cFrontend, "ast.c"),
    path.join(cFrontend, "parser-expression.c"),
    path.join(cFrontend, "parser-statement.c"),
    path.join(cFrontend, "string-stream.c"),
    path.join(cFrontend, "mini-function.c"),
    path.join(runtime, "runtime.c"),
    path.join(stdArray, "minilang-array.c"),
    path.join(stdString, "minilang-string.c"),
    "-o", executable
], { cwd: root, stdio: "inherit" });

if (result.error) {
    console.error(`Could not start C compiler '${compiler}': ${result.error.message}`);
    process.exit(1);
}
if (result.status !== 0) {
    console.error(`C compiler failed${result.signal ? ` with signal ${result.signal}` : ` with exit code ${result.status}`}.`);
    process.exit(1);
}
