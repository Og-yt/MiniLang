export class DesignError extends Error {
    constructor(message: string) {
        super(message);
        this.name = "DesignError";
    }
}

interface Token {
    kind: "eof" | "identifier" | "string" | "{" | "}" | ";";
    value: string;
    line: number;
    column: number;
}

interface Module {
    name: string;
    responsibility: string;
    dependencies: string[];
}

interface Design {
    title: string;
    modules: Module[];
}

class DesignParser {
    private position = 0;
    private line = 1;
    private column = 1;
    private current: Token;

    constructor(private readonly source: string) {
        this.current = this.nextToken();
    }

    parse(): Design {
        this.expectIdentifier("design");
        const title = this.expect("string").value;
        this.expect("{");

        const modules: Module[] = [];
        while (this.current.kind !== "}") {
            if (this.current.kind === "identifier" && this.current.value === "module") {
                modules.push(this.parseModule());
            } else {
                this.fail("expected a module declaration or '}'");
            }
        }
        this.expect("}");
        if (this.currentKind() !== "eof") this.fail("unexpected content after the design block");
        if (modules.length === 0) this.fail("a design must contain at least one module");

        this.validateModules(modules);
        return { title, modules };
    }

    private parseModule(): Module {
        this.expectIdentifier("module");
        const name = this.expect("string").value;
        this.expect("{");

        let responsibility: string | undefined;
        const dependencies: string[] = [];
        while (this.current.kind !== "}") {
            if (this.current.kind === "identifier" && this.current.value === "responsibility") {
                if (responsibility !== undefined) this.fail("a module can have only one responsibility");
                this.advance();
                responsibility = this.expect("string").value;
                this.expect(";");
            } else if (this.current.kind === "identifier" && this.current.value === "depends_on") {
                this.advance();
                dependencies.push(this.expect("string").value);
                this.expect(";");
            } else {
                this.fail("expected 'responsibility', 'depends_on', or '}'");
            }
        }
        this.expect("}");
        if (responsibility === undefined || responsibility.trim() === "") {
            this.fail(`module '${name}' must have a non-empty responsibility`);
        }
        return { name, responsibility, dependencies };
    }

    private validateModules(modules: Module[]): void {
        const names = new Set<string>();
        for (const module of modules) {
            if (module.name.trim() === "") this.fail("module names cannot be empty");
            if (names.has(module.name)) this.fail(`duplicate module '${module.name}'`);
            names.add(module.name);
        }

        for (const module of modules) {
            const dependencies = new Set<string>();
            for (const dependency of module.dependencies) {
                if (dependency === module.name) this.fail(`module '${module.name}' cannot depend on itself`);
                if (dependencies.has(dependency)) {
                    this.fail(`module '${module.name}' lists dependency '${dependency}' more than once`);
                }
                if (!names.has(dependency)) {
                    this.fail(`module '${module.name}' depends on unknown module '${dependency}'`);
                }
                dependencies.add(dependency);
            }
        }
    }

    private expectIdentifier(value: string): void {
        if (this.current.kind !== "identifier" || this.current.value !== value) {
            this.fail(`expected '${value}'`);
        }
        this.advance();
    }

    private expect(kind: Token["kind"]): Token {
        if (this.current.kind !== kind) this.fail(`expected '${kind}'`);
        const token = this.current;
        this.advance();
        return token;
    }

    private advance(): void {
        this.current = this.nextToken();
    }

    private currentKind(): Token["kind"] {
        return this.current.kind;
    }

    private fail(message: string): never {
        throw new DesignError(`${message} at line ${this.current.line}, column ${this.current.column}`);
    }

    private nextToken(): Token {
        this.skipTrivia();
        const line = this.line;
        const column = this.column;
        const character = this.source[this.position];
        if (character === undefined) return { kind: "eof", value: "", line, column };

        if (character === "{" || character === "}" || character === ";") {
            this.consume();
            return { kind: character, value: character, line, column };
        }
        if (/[A-Za-z_]/.test(character)) {
            let value = "";
            while (/[A-Za-z0-9_]/.test(this.source[this.position] || "")) {
                value += this.consume();
            }
            return { kind: "identifier", value, line, column };
        }
        if (character === "\"") return this.readString(line, column);
        this.fail(`unexpected character '${character}'`);
    }

    private readString(line: number, column: number): Token {
        const start = this.position;
        this.consume();
        let escaped = false;
        while (this.position < this.source.length) {
            const character = this.consume();
            if (character === "\n" || character === "\r") {
                this.fail("newline in string literal");
            }
            if (!escaped && character === "\"") {
                const raw = this.source.slice(start, this.position);
                let value: unknown;
                try {
                    value = JSON.parse(raw) as unknown;
                } catch {
                    this.fail("invalid string escape");
                }
                if (typeof value !== "string" || value.includes("\0")) {
                    this.fail("strings must not contain NUL characters");
                }
                return { kind: "string", value, line, column };
            }
            if (!escaped && character === "\\") escaped = true;
            else escaped = false;
        }
        this.fail("unterminated string literal");
    }

    private skipTrivia(): void {
        while (this.position < this.source.length) {
            const character = this.source[this.position];
            if (/\s/.test(character)) {
                this.consume();
            } else if (character === "/" && this.source[this.position + 1] === "/") {
                while (this.position < this.source.length && this.source[this.position] !== "\n") {
                    this.consume();
                }
            } else {
                break;
            }
        }
    }

    private consume(): string {
        const character = this.source[this.position++];
        if (character === "\n") {
            this.line++;
            this.column = 1;
        } else {
            this.column++;
        }
        return character;
    }
}

export function generateDesignDocument(source: string): string {
    if (typeof source !== "string") throw new DesignError("design source must be a string");
    const design = new DesignParser(source).parse();
    const rows = design.modules.map(module => {
        const dependencies = module.dependencies.length === 0
            ? "なし"
            : module.dependencies.map(escapeMarkdown).join(", ");
        return `| ${escapeMarkdown(module.name)} | ${escapeMarkdown(module.responsibility)} | ${dependencies} |`;
    });
    return [
        `# ${escapeMarkdown(design.title)}`,
        "",
        "## モジュール",
        "",
        "| モジュール | 責務 | 依存先 |",
        "| --- | --- | --- |",
        ...rows,
        ""
    ].join("\n");
}

function escapeMarkdown(value: string): string {
    return value
        .replace(/&/g, "&amp;")
        .replace(/</g, "&lt;")
        .replace(/>/g, "&gt;")
        .replace(/[\\`*_{}\[\]()#+.!|]/g, "\\$&")
        .replace(/\r?\n/g, "<br>");
}
