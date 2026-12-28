import { spawnSync } from "node:child_process";
import { join } from "node:path";

export class MiniLangError extends Error {
    constructor(message: string) {
        super(message);
        this.name = "MiniLangError";
    }
}

export type Value =
    | { kind: "int"; value: bigint }
    | { kind: "double"; value: number }
    | { kind: "bool"; value: boolean }
    | { kind: "string"; value: string }
    | { kind: "array"; value: bigint[] }
    | { kind: "struct"; name: string; fields: { name: string; value: Value }[] }
    | { kind: "function"; parameters: unknown[]; returnType: "int" | "double" | "string"; body: unknown[] };

const sourceLimit = 16 * 1024 * 1024;
const outputLimit = 1024 * 1024;

function invalidOutput(): never {
    throw new MiniLangError("Error: invalid native runtime output");
}

function parseInteger(value: unknown): bigint {
    if (typeof value !== "string" || !/^-?(0|[1-9][0-9]{0,18})$/.test(value)) return invalidOutput();
    const result = BigInt(value);
    if (result < -(1n << 63n) || result > (1n << 63n) - 1n) return invalidOutput();
    return result;
}

function parseValue(value: unknown): Value {
    if (!Array.isArray(value) || value.length !== 2) return invalidOutput();
    const [kind, data] = value as unknown[];
    switch (kind) {
        case "int":
            return { kind, value: parseInteger(data) };
        case "double":
            if (typeof data !== "string" ||
                !/^(?:-?(?:[0-9]+(?:\.[0-9]+)?(?:e[+-]?[0-9]+)?|Infinity)|NaN)$/i.test(data)) {
                return invalidOutput();
            }
            return { kind, value: Number(data) };
        case "bool":
            if (typeof data !== "boolean") return invalidOutput();
            return { kind, value: data };
        case "string":
            if (typeof data !== "string") return invalidOutput();
            return { kind, value: data };
        case "array":
            if (!Array.isArray(data)) return invalidOutput();
            return { kind, value: data.map(parseInteger) };
        case "struct": {
            if (!Array.isArray(data) || data.length !== 2 ||
                typeof data[0] !== "string" || !Array.isArray(data[1])) {
                return invalidOutput();
            }

            const fields = data[1].map((field): { name: string; value: Value } => {
                if (!Array.isArray(field) || field.length !== 2 || typeof field[0] !== "string") {
                    return invalidOutput();
                }

                return { name: field[0], value: parseValue(field[1]) };
            });
            
            return { kind, name: data[0], fields };
        }
        default:
            return invalidOutput();
    }
}

export function runSource(source: string): Value[] {
    if (typeof source !== "string") {
        throw new MiniLangError("Error: source must be a string");
    }
    if (Buffer.byteLength(source, "utf8") > sourceLimit) {
        throw new MiniLangError("Error: source exceeds 16 MiB limit");
    }
    const executable = join(__dirname, "node_modules", ".cache", "minilang",
        process.platform === "win32" ? "codegen.exe" : "codegen");
    const result = spawnSync(executable, ["--run"], {
        input: Buffer.from(source, "utf8"),
        encoding: "utf8",
        timeout: 30_000,
        maxBuffer: 16 * 1024 * 1024,
        windowsHide: true
    });
    if (result.error) {
        if ("code" in result.error && result.error.code === "ETIMEDOUT") {
            throw new MiniLangError("Runtime error: execution exceeded 30 seconds");
        }
        if ("code" in result.error && result.error.code === "ENOBUFS") {
            throw new MiniLangError("Runtime error: output exceeds 1 MiB limit");
        }
        throw new MiniLangError(`Error: could not run native runtime: ${result.error.message}`);
    }
    if (result.status !== 0) {
        const detail = result.stderr.trim() || (result.signal ? `signal ${result.signal}` : `exit code ${result.status}`);
        throw new MiniLangError(detail);
    }
    let output: unknown;
    try {
        output = JSON.parse(result.stdout) as unknown;
    } catch (error) {
        if (error instanceof SyntaxError) return invalidOutput();
        throw error;
    }
    if (!Array.isArray(output)) return invalidOutput();
    const values = output.map(parseValue);
    if (Buffer.byteLength(formatOutput(values), "utf8") > outputLimit) {
        throw new MiniLangError("Runtime error: output exceeds 1 MiB limit");
    }
    return values;
}

export function formatValue(value: Value): string {
    switch (value.kind) {
        case "int":
        case "double":
            return value.value.toString();
        case "bool":
            return value.value ? "True" : "False";
        case "string":
            return value.value;
        case "array":
            return `[${value.value.map(item => item.toString()).join(",")}]`;
        case "struct":
            return `${value.name} { ${value.fields.map(field =>
                `${field.name}: ${formatValue(field.value)}`).join(", ")} }`;
        case "function":
            throw new MiniLangError("Runtime error: cannot print a function");
    }
}

export function formatOutput(values: Value[]): string {
    return values.map(formatValue).join("\n") + (values.length === 0 ? "" : "\n");
}
