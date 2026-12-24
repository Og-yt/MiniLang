import { app, BrowserWindow, dialog, ipcMain } from "electron";
import { promises as fs } from "node:fs";
import * as path from "node:path";
import { formatOutput, MiniLangError, runSource } from "./interpreter";
import { generateDesignDocument } from "./design";

function isRecord(value: unknown): value is Record<string, unknown> {
    return typeof value === "object" && value !== null && !Array.isArray(value);
}

function createWindow(): void {
    const win = new BrowserWindow({
        width: 1200,
        height: 800,
        minWidth: 700,
        minHeight: 450,
        title: "MiniLang Editor",
        webPreferences: {
            preload: path.join(__dirname, "preload.js"),
            nodeIntegration: false,
            contextIsolation: true
        }
    });

    void win.loadFile(path.join(__dirname, "index.html"));
}

ipcMain.handle("file:open", async () => {
    const result = await dialog.showOpenDialog({ properties: ["openFile"] });
    if (result.canceled) return null;
    const filePath = result.filePaths[0];
    return { path: filePath, content: await fs.readFile(filePath, "utf8") };
});

ipcMain.handle("file:read", async (_event, filePath: string) => ({
    path: filePath,
    content: await fs.readFile(filePath, "utf8")
}));

ipcMain.handle("file:save", async (_event, filePath: string | null, content: string) => {
    if (!filePath) {
        const result = await dialog.showSaveDialog({
            defaultPath: "untitled.mini",
            filters: [{ name: "MiniLang", extensions: ["mini"] }, { name: "All files", extensions: ["*"] }]
        });
        if (result.canceled || !result.filePath) return null;
        filePath = result.filePath;
    }
    await fs.writeFile(filePath, content, "utf8");
    return filePath;
});

ipcMain.handle("folder:open", async () => {
    const result = await dialog.showOpenDialog({ properties: ["openDirectory"] });
    return result.canceled ? null : result.filePaths[0];
});

ipcMain.handle("folder:list", async (_event, folder: string) => {
    const entries = await fs.readdir(folder, { withFileTypes: true });
    return entries
        .filter(entry => (entry.isFile() || entry.isDirectory()) &&
            ![".git", "bin", "obj", "node_modules", "dist-newstyle"].includes(entry.name))
        .sort((a, b) => Number(b.isDirectory()) - Number(a.isDirectory()) || a.name.localeCompare(b.name))
        .map(entry => ({
            name: entry.name,
            path: path.join(folder, entry.name),
            isDirectory: entry.isDirectory()
        }));
});

ipcMain.handle("minilang:grammar", async () => {
    const grammarDirectory = path.join(__dirname, "highlight", "syntaxes", "minilang");
    const grammarPath = path.join(grammarDirectory, "mini.tmLanguage.json");
    const grammar = JSON.parse(await fs.readFile(grammarPath, "utf8")) as Record<string, unknown>;
    const fragmentNames = [
        "strings.json",
        "declarations.json",
        "control.json",
        "types.json",
        "functions.json",
        "literals.json",
        "operators.json",
        "punctuation.json",
        "mold.json",
        "identifiers.json",
    ];
    const patterns: unknown[] = [];
    for (const fragmentName of fragmentNames) {
        const fragment = JSON.parse(
            await fs.readFile(path.join(grammarDirectory, fragmentName), "utf8")
        ) as unknown;
        if (!isRecord(fragment) || !Array.isArray(fragment.patterns)) {
            throw new Error(`Invalid MiniLang syntax fragment: ${fragmentName}`);
        }
        patterns.push(...fragment.patterns);
    }
    return { ...grammar, patterns };
});

ipcMain.handle("minilang:run", async (_event, source: string) => {
    try {
        return { output: formatOutput(runSource(source)), exitCode: 0 };
    } catch (error) {
        if (error instanceof MiniLangError) {
            return { output: `${error.message}\n`, exitCode: 1 };
        }
        throw error;
    }
});

ipcMain.handle("minilang:export-design", async (_event, source: string) => {
    const document = generateDesignDocument(source);
    const result = await dialog.showSaveDialog({
        defaultPath: "architecture.md",
        filters: [{ name: "Markdown", extensions: ["md"] }, { name: "All files", extensions: ["*"] }]
    });
    if (result.canceled || !result.filePath) return null;
    await fs.writeFile(result.filePath, document, "utf8");
    return result.filePath;
});

app.whenReady().then(() => {
    createWindow();
    app.on("activate", () => {
        if (BrowserWindow.getAllWindows().length === 0) createWindow();
    });
});

app.on("window-all-closed", () => {
    if (process.platform !== "darwin") app.quit();
});
