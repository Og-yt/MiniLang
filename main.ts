import { app, BrowserWindow, dialog, ipcMain } from "electron";
import { promises as fs } from "node:fs";
import * as path from "node:path";
import { formatOutput, MiniLangError, runSource } from "./interpreter";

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
    const grammarPath = path.join(__dirname, "highlight", "syntaxes", "minilang", "mini.tmLanguage.json");
    return JSON.parse(await fs.readFile(grammarPath, "utf8")) as unknown;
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

app.whenReady().then(() => {
    createWindow();
    app.on("activate", () => {
        if (BrowserWindow.getAllWindows().length === 0) createWindow();
    });
});

app.on("window-all-closed", () => {
    if (process.platform !== "darwin") app.quit();
});
