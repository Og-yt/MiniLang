const { spawnSync } = require("node:child_process");
const fs = require("node:fs");
const path = require("node:path");

const root = path.join(__dirname, "..");
const outputDirectory = path.join(root, "node_modules", ".cache", "minilang");
fs.mkdirSync(outputDirectory, { recursive: true });

const executable = path.join(outputDirectory, process.platform === "win32" ? "codegen.exe" : "codegen");
const compiler = process.env.CC || "clang";
const result = spawnSync(compiler, [
    "-std=c11", "-Wall", "-Wextra", "-g",
    path.join(__dirname, "codegen.c"),
    path.join(__dirname, "minilang.c"),
    path.join(__dirname, "parser-core.c"),
    path.join(__dirname, "lexer.c"),
    path.join(__dirname, "ast.c"),
    path.join(__dirname, "parser-expression.c"),
    path.join(__dirname, "parser-statement.c"),
    path.join(__dirname, "string-stream.c"),
    path.join(__dirname, "mini-function.c"),
    path.join(__dirname, "runtime.c"),
    path.join(__dirname, "string", "minilang-string.c"),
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
