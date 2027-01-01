const fs = require("node:fs");
const path = require("node:path");

const root = path.join(__dirname, "..", "..");
const assets = path.join(root, "app", "assets");
const output = path.join(root, "dist", "app");

fs.mkdirSync(output, { recursive: true });
fs.cpSync(assets, output, { recursive: true, force: true });
