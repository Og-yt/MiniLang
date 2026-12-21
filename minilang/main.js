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
const node_child_process_1 = require("node:child_process");
const node_fs_1 = require("node:fs");
const path = __importStar(require("node:path"));
const projectRoot = path.join(__dirname, "minilang");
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
    const grammarPath = path.join(projectRoot, "highlight", "syntaxes", "minilang", "mini.tmLanguage.json");
    return JSON.parse(await node_fs_1.promises.readFile(grammarPath, "utf8"));
});
electron_1.ipcMain.handle("minilang:run", async (_event, source) => {
    return new Promise((resolve, reject) => {
        const child = (0, node_child_process_1.spawn)("cabal", ["run", "minilang"], {
            cwd: projectRoot,
            windowsHide: true,
            shell: false
        });
        let output = "";
        child.stdout.setEncoding("utf8").on("data", (chunk) => { output += chunk; });
        child.stderr.setEncoding("utf8").on("data", (chunk) => { output += chunk; });
        child.on("error", reject);
        child.stdin.on("error", error => {
            if (error.code !== "EPIPE")
                reject(error);
        });
        child.on("close", (exitCode, signal) => {
            if (signal) {
                reject(new Error(`MiniLang was terminated by ${signal}.`));
                return;
            }
            resolve({ output, exitCode });
        });
        child.stdin.end(source, "utf8");
    });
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
