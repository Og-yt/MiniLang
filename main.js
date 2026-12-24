"use strict";
var __createBinding = (this && this.__createBinding) || (Object.create ? (function(o, m, k, k2) {
    if (k2 === undefined) k2 = k;
    var desc = Object.getOwnPropertyDescriptor(m, k);
    if (!desc || ("get" in desc ? !m.__esModule : desc.writable || desc.configurable)) {
      desc = { enumerable: true, get: function() { return m[k]; } };
    }
    Object.defineProperty(o, k2, desc);
}) : (function(o, m, k, k2) {
    if (k2 === undefined) k2 = k;
    o[k2] = m[k];
}));
var __setModuleDefault = (this && this.__setModuleDefault) || (Object.create ? (function(o, v) {
    Object.defineProperty(o, "default", { enumerable: true, value: v });
}) : function(o, v) {
    o["default"] = v;
});
var __importStar = (this && this.__importStar) || (function () {
    var ownKeys = function(o) {
        ownKeys = Object.getOwnPropertyNames || function (o) {
            var ar = [];
            for (var k in o) if (Object.prototype.hasOwnProperty.call(o, k)) ar[ar.length] = k;
            return ar;
        };
        return ownKeys(o);
    };
    return function (mod) {
        if (mod && mod.__esModule) return mod;
        var result = {};
        if (mod != null) for (var k = ownKeys(mod), i = 0; i < k.length; i++) if (k[i] !== "default") __createBinding(result, mod, k[i]);
        __setModuleDefault(result, mod);
        return result;
    };
})();
Object.defineProperty(exports, "__esModule", { value: true });
const electron_1 = require("electron");
const node_fs_1 = require("node:fs");
const path = __importStar(require("node:path"));
const interpreter_1 = require("./interpreter");
const design_1 = require("./design");
function isRecord(value) {
    return typeof value === "object" && value !== null && !Array.isArray(value);
}
function createWindow() {
    const win = new electron_1.BrowserWindow({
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
electron_1.ipcMain.handle("file:open", async () => {
    const result = await electron_1.dialog.showOpenDialog({ properties: ["openFile"] });
    if (result.canceled)
        return null;
    const filePath = result.filePaths[0];
    return { path: filePath, content: await node_fs_1.promises.readFile(filePath, "utf8") };
});
electron_1.ipcMain.handle("file:read", async (_event, filePath) => ({
    path: filePath,
    content: await node_fs_1.promises.readFile(filePath, "utf8")
}));
electron_1.ipcMain.handle("file:save", async (_event, filePath, content) => {
    if (!filePath) {
        const result = await electron_1.dialog.showSaveDialog({
            defaultPath: "untitled.mini",
            filters: [{ name: "MiniLang", extensions: ["mini"] }, { name: "All files", extensions: ["*"] }]
        });
        if (result.canceled || !result.filePath)
            return null;
        filePath = result.filePath;
    }
    await node_fs_1.promises.writeFile(filePath, content, "utf8");
    return filePath;
});
electron_1.ipcMain.handle("folder:open", async () => {
    const result = await electron_1.dialog.showOpenDialog({ properties: ["openDirectory"] });
    return result.canceled ? null : result.filePaths[0];
});
electron_1.ipcMain.handle("folder:list", async (_event, folder) => {
    const entries = await node_fs_1.promises.readdir(folder, { withFileTypes: true });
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
electron_1.ipcMain.handle("minilang:grammar", async () => {
    const grammarDirectory = path.join(__dirname, "highlight", "syntaxes", "minilang");
    const grammarPath = path.join(grammarDirectory, "mini.tmLanguage.json");
    const grammar = JSON.parse(await node_fs_1.promises.readFile(grammarPath, "utf8"));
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
    const patterns = [];
    for (const fragmentName of fragmentNames) {
        const fragment = JSON.parse(await node_fs_1.promises.readFile(path.join(grammarDirectory, fragmentName), "utf8"));
        if (!isRecord(fragment) || !Array.isArray(fragment.patterns)) {
            throw new Error(`Invalid MiniLang syntax fragment: ${fragmentName}`);
        }
        patterns.push(...fragment.patterns);
    }
    return { ...grammar, patterns };
});
electron_1.ipcMain.handle("minilang:run", async (_event, source) => {
    try {
        return { output: (0, interpreter_1.formatOutput)((0, interpreter_1.runSource)(source)), exitCode: 0 };
    }
    catch (error) {
        if (error instanceof interpreter_1.MiniLangError) {
            return { output: `${error.message}\n`, exitCode: 1 };
        }
        throw error;
    }
});
electron_1.ipcMain.handle("minilang:export-design", async (_event, source) => {
    const document = (0, design_1.generateDesignDocument)(source);
    const result = await electron_1.dialog.showSaveDialog({
        defaultPath: "architecture.md",
        filters: [{ name: "Markdown", extensions: ["md"] }, { name: "All files", extensions: ["*"] }]
    });
    if (result.canceled || !result.filePath)
        return null;
    await node_fs_1.promises.writeFile(result.filePath, document, "utf8");
    return result.filePath;
});
electron_1.app.whenReady().then(() => {
    createWindow();
    electron_1.app.on("activate", () => {
        if (electron_1.BrowserWindow.getAllWindows().length === 0)
            createWindow();
    });
});
electron_1.app.on("window-all-closed", () => {
    if (process.platform !== "darwin")
        electron_1.app.quit();
});
