const { spawnSync } = require("node:child_process");
const fs = require("node:fs");
const path = require("node:path");

const root = path.join(__dirname, "..", "..");
const legacyFrontend = path.join(root, "src", "frontend", "legacy");
const runtime = path.join(root, "src", "runtime");
const outputDirectory = path.join(root, "node_modules", ".cache", "minilang");
fs.mkdirSync(outputDirectory, { recursive: true });

const executable = path.join(outputDirectory, process.platform === "win32" ? "codegen.exe" : "codegen");
const compiler = process.env.CC || "clang";
const result = spawnSync(compiler, [
    "-std=c11", "-Wall", "-Wextra", "-g",
    `-I${legacyFrontend}`,
    `-I${runtime}`,
    path.join(__dirname, "codegen.c"),
    path.join(legacyFrontend, "minilang.c"),
    path.join(legacyFrontend, "parser-core.c"),
    path.join(legacyFrontend, "lexer.c"),
    path.join(legacyFrontend, "ast.c"),
    path.join(legacyFrontend, "parser-expression.c"),
    path.join(legacyFrontend, "parser-statement.c"),
    path.join(legacyFrontend, "string-stream.c"),
    path.join(legacyFrontend, "mini-function.c"),
    path.join(runtime, "runtime.c"),
    path.join(runtime, "string", "minilang-string.c"),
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
