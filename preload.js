"use strict";
Object.defineProperty(exports, "__esModule", { value: true });
const electron_1 = require("electron");
const api = {
    openFile: () => electron_1.ipcRenderer.invoke("file:open"),
    readFile: path => electron_1.ipcRenderer.invoke("file:read", path),
    saveFile: (path, content) => electron_1.ipcRenderer.invoke("file:save", path, content),
    openFolder: () => electron_1.ipcRenderer.invoke("folder:open"),
    listFolder: path => electron_1.ipcRenderer.invoke("folder:list", path),
    grammar: () => electron_1.ipcRenderer.invoke("minilang:grammar"),
    run: source => electron_1.ipcRenderer.invoke("minilang:run", source),
    exportDesign: source => electron_1.ipcRenderer.invoke("minilang:export-design", source)
};
electron_1.contextBridge.exposeInMainWorld("editorAPI", api);
