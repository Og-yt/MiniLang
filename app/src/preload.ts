import { contextBridge, ipcRenderer } from "electron";

export interface EditorFile {
    path: string;
    content: string;
}

export interface DirectoryEntry {
    name: string;
    path: string;
    isDirectory: boolean;
}

export interface EditorAPI {
    openFile(): Promise<EditorFile | null>;
    readFile(path: string): Promise<EditorFile>;
    saveFile(path: string | null, content: string): Promise<string | null>;
    openFolder(): Promise<string | null>;
    listFolder(path: string): Promise<DirectoryEntry[]>;
    grammar(): Promise<unknown>;
    run(source: string): Promise<{ output: string; exitCode: number | null }>;
    exportDesign(source: string): Promise<string | null>;
}

const api: EditorAPI = {
    openFile: () => ipcRenderer.invoke("file:open"),
    readFile: path => ipcRenderer.invoke("file:read", path),
    saveFile: (path, content) => ipcRenderer.invoke("file:save", path, content),
    openFolder: () => ipcRenderer.invoke("folder:open"),
    listFolder: path => ipcRenderer.invoke("folder:list", path),
    grammar: () => ipcRenderer.invoke("minilang:grammar"),
    run: source => ipcRenderer.invoke("minilang:run", source),
    exportDesign: source => ipcRenderer.invoke("minilang:export-design", source)
};

contextBridge.exposeInMainWorld("editorAPI", api);
