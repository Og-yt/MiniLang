interface Window {
    editorAPI: import("./preload").EditorAPI;
}

type DirectoryEntry = import("./preload").DirectoryEntry;
type EditorFile = import("./preload").EditorFile;

function element<T extends HTMLElement>(id: string): T {
    const result = document.getElementById(id);
    if (!result) throw new Error(`Missing element: ${id}`);
    return result as T;
}

const editor = element<HTMLTextAreaElement>("editor");
const highlight = element<HTMLElement>("highlight");
const output = element<HTMLElement>("output");
const filename = element<HTMLElement>("filename");
const cursorStatus = element<HTMLElement>("cursor");
const lineNumbers = element<HTMLElement>("line-numbers");
const tree = element<HTMLElement>("tree");
const explorer = element<HTMLElement>("explorer");
const runButton = element<HTMLButtonElement>("run");
const designButton = element<HTMLButtonElement>("generate-design");
let currentPath: string | null = null;
let savedContent = "";
let running = false;

interface HighlightRule {
    expression: RegExp;
    name: string | undefined;
    captures: Map<number, string>;
}

let highlightRules: HighlightRule[] = [];

function syncHighlightScroll(): void {
    highlight.style.width = `${editor.clientWidth}px`;
    highlight.style.height = `${editor.clientHeight}px`;
    lineNumbers.style.height = `${editor.clientHeight}px`;
    highlight.scrollTop = editor.scrollTop;
    highlight.scrollLeft = editor.scrollLeft;
    lineNumbers.scrollTop = editor.scrollTop;
}

function isRecord(value: unknown): value is Record<string, unknown> {
    return typeof value === "object" && value !== null && !Array.isArray(value);
}

function parseGrammar(grammar: unknown): HighlightRule[] {
    if (!isRecord(grammar) || !Array.isArray(grammar.patterns)) {
        throw new Error("Invalid MiniLang syntax grammar: patterns are missing.");
    }
    return grammar.patterns.map((pattern: unknown) => {
        if (!isRecord(pattern) || typeof pattern.match !== "string" ||
            (pattern.name !== undefined && typeof pattern.name !== "string")) {
            throw new Error("Invalid MiniLang syntax grammar: unsupported pattern.");
        }
        const captures = new Map<number, string>();
        if (pattern.captures !== undefined) {
            if (!isRecord(pattern.captures)) throw new Error("Invalid MiniLang syntax grammar: captures.");
            for (const [index, capture] of Object.entries(pattern.captures)) {
                if (!/^[1-9]\d*$/.test(index) || !isRecord(capture) || typeof capture.name !== "string") {
                    throw new Error("Invalid MiniLang syntax grammar: capture.");
                }
                captures.set(Number(index), capture.name);
            }
        }
        return { expression: new RegExp(pattern.match, "dgu"), name: pattern.name, captures };
    });
}

function tokenClass(scope: string): string {
    if (scope.startsWith("string.")) return "token-string";
    if (scope.startsWith("keyword.operator")) return "token-operator";
    if (scope.startsWith("keyword.")) return "token-keyword";
    if (scope.startsWith("constant.language.mold")) return "token-mold";
    if (scope.startsWith("constant.numeric")) return "token-number";
    if (scope.startsWith("constant.")) return "token-type";
    if (scope.startsWith("support.function")) return "token-function";
    if (scope.startsWith("variable.")) return "token-variable";
    return "";
}

function renderHighlight(): void {
    const source = editor.value;
    const fragment = document.createDocumentFragment();
    const matches: (RegExpExecArray | null | undefined)[] = highlightRules.map(() => undefined);
    let position = 0;

    function append(text: string, scope?: string): void {
        const className = scope && tokenClass(scope);
        if (!className) {
            fragment.append(document.createTextNode(text));
        } else {
            const span = document.createElement("span");
            span.className = className;
            span.textContent = text;
            fragment.append(span);
        }
    }

    while (position < source.length) {
        let selected = -1;
        for (let i = 0; i < highlightRules.length; i++) {
            const rule = highlightRules[i];
            if (matches[i] === undefined || (matches[i] !== null && matches[i]!.index < position)) {
                rule.expression.lastIndex = position;
                matches[i] = rule.expression.exec(source);
            }
            const match = matches[i];
            if (match && (selected < 0 || match.index < matches[selected]!.index)) selected = i;
        }
        if (selected < 0) break;
        const rule = highlightRules[selected];
        const match = matches[selected]!;
        if (match[0].length === 0) throw new Error("Invalid MiniLang syntax grammar: empty match.");
        append(source.slice(position, match.index));
        if (rule.captures.size && match.indices) {
            let capturePosition = match.index;
            const captures = [...rule.captures]
                .map(([index, scope]) => ({ range: match.indices![index], scope }))
                .filter((capture): capture is { range: [number, number]; scope: string } => capture.range !== undefined)
                .sort((a, b) => a.range[0] - b.range[0]);
            for (const { range, scope } of captures) {
                if (range[0] < capturePosition) continue;
                append(source.slice(capturePosition, range[0]), rule.name);
                append(source.slice(range[0], range[1]), scope);
                capturePosition = range[1];
            }
            append(source.slice(capturePosition, match.index + match[0].length), rule.name);
        } else {
            append(match[0], rule.name);
        }
        position = match.index + match[0].length;
    }
    append(source.slice(position));
    append("\n");
    highlight.replaceChildren(fragment);
    syncHighlightScroll();
}

function basename(filePath: string): string {
    return filePath.split(/[\\/]/).pop() || filePath;
}

function updateEditor(): void {
    const dirty = editor.value !== savedContent;
    filename.textContent = `${currentPath ? basename(currentPath) : "Untitled"}${dirty ? " •" : ""}`;
    document.title = `${filename.textContent} - MiniLang Editor`;
    const beforeCursor = editor.value.slice(0, editor.selectionStart).split("\n");
    cursorStatus.textContent = `Ln ${beforeCursor.length}, Col ${beforeCursor[beforeCursor.length - 1].length + 1}`;
    lineNumbers.textContent = Array.from({ length: editor.value.split("\n").length }, (_, i) => i + 1).join("\n");
}

function reportError(error: unknown): void {
    output.textContent = error instanceof Error ? error.message : String(error);
}

function confirmDiscard(): boolean {
    return editor.value === savedContent || window.confirm("未保存の変更を破棄しますか？");
}

function showFile(file: EditorFile): void {
    currentPath = file.path;
    editor.value = file.content;
    savedContent = file.content;
    updateEditor();
    renderHighlight();
}

async function openFile(): Promise<void> {
    if (!confirmDiscard()) return;
    const file = await window.editorAPI.openFile();
    if (file) showFile(file);
}

async function saveFile(): Promise<void> {
    const content = editor.value;
    const savedPath = await window.editorAPI.saveFile(currentPath, content);
    if (savedPath) {
        currentPath = savedPath;
        savedContent = content;
        updateEditor();
    }
}

async function populateFolder(container: HTMLElement, folder: string): Promise<void> {
    const entries = await window.editorAPI.listFolder(folder);
    container.replaceChildren(...entries.map(createEntry));
}

function createEntry(entry: DirectoryEntry): HTMLElement {
    if (entry.isDirectory) {
        const details = document.createElement("details");
        const summary = document.createElement("summary");
        const children = document.createElement("div");
        summary.textContent = entry.name;
        details.append(summary, children);
        details.addEventListener("toggle", () => {
            if (details.open && !details.dataset.loaded) {
                void populateFolder(children, entry.path).then(() => {
                    details.dataset.loaded = "true";
                }).catch(reportError);
            }
        });
        return details;
    }
    const button = document.createElement("button");
    button.className = "tree-file";
    button.textContent = entry.name;
    button.addEventListener("click", () => {
        if (!confirmDiscard()) return;
        void window.editorAPI.readFile(entry.path).then(showFile).catch(reportError);
    });
    return button;
}

async function openFolder(): Promise<void> {
    const folder = await window.editorAPI.openFolder();
    if (!folder) return;
    const entries = await window.editorAPI.listFolder(folder);
    element<HTMLElement>("folder-name").textContent = basename(folder);
    tree.replaceChildren(...entries.map(createEntry));
    explorer.hidden = false;
}

async function run(): Promise<void> {
    if (running) return;
    running = true;
    runButton.disabled = true;
    output.textContent = "Running MiniLang…";
    try {
        const result = await window.editorAPI.run(editor.value);
        output.textContent = result.output || (result.exitCode === 0 ? "(出力なし)" : "");
        if (result.exitCode !== 0) output.textContent += `\nMiniLang exited with code ${result.exitCode}.`;
    } finally {
        running = false;
        runButton.disabled = false;
    }
}

async function generateDesign(): Promise<void> {
    designButton.disabled = true;
    output.textContent = "設計書を生成しています…";
    try {
        const savedPath = await window.editorAPI.exportDesign(editor.value);
        output.textContent = savedPath ? `設計書を保存しました: ${savedPath}` : "設計書の保存をキャンセルしました。";
    } finally {
        designButton.disabled = false;
    }
}

function bind(id: string, action: () => Promise<void>): void {
    element<HTMLButtonElement>(id).addEventListener("click", () => { void action().catch(reportError); });
}

bind("open-file", openFile);
bind("open-folder", openFolder);
bind("save", saveFile);
bind("run", run);
bind("generate-design", generateDesign);
element<HTMLButtonElement>("toggle-explorer").addEventListener("click", () => { explorer.hidden = !explorer.hidden; });
editor.addEventListener("input", () => {
    updateEditor();
    renderHighlight();
});
editor.addEventListener("click", updateEditor);
editor.addEventListener("keyup", updateEditor);
editor.addEventListener("scroll", () => {
    syncHighlightScroll();
});
new ResizeObserver(syncHighlightScroll).observe(editor);
window.addEventListener("keydown", event => {
    if (event.ctrlKey && event.key.toLowerCase() === "s") {
        event.preventDefault();
        void saveFile().catch(reportError);
    } else if (event.key === "F5") {
        event.preventDefault();
        void run().catch(reportError);
    }
});
window.addEventListener("beforeunload", event => {
    if (editor.value !== savedContent) event.returnValue = false;
});
updateEditor();
renderHighlight();
void window.editorAPI.grammar().then(grammar => {
    highlightRules = parseGrammar(grammar);
    renderHighlight();
}).catch(reportError);
