const { app } = require("electron");
const assert = require("node:assert/strict");

app.on("browser-window-created", (_event, win) => {
    win.webContents.once("did-finish-load", async () => {
        try {
            const result = await win.webContents.executeJavaScript(`(async () => {
                const editor = document.querySelector("#editor");
                const highlight = document.querySelector("#highlight");
                const output = document.querySelector("#output");
                const run = document.querySelector("#run");
                const source = 'let 名前 = 12;\\nprint("let \\\\"x\\\\" <b>");\\nif (true) { print(名前); }';
                editor.value = source;
                editor.dispatchEvent(new Event("input", { bubbles: true }));
                for (let i = 0; i < 100 && !highlight.querySelector(".token-keyword"); i++) {
                    await new Promise(resolve => setTimeout(resolve, 50));
                }
                const tokens = [...highlight.querySelectorAll("span")].map(node => [node.className, node.textContent]);
                const original = highlight.textContent;
                const hasHtml = Boolean(highlight.querySelector("b"));
                editor.value = 'print("unfinished let';
                editor.dispatchEvent(new Event("input", { bubbles: true }));
                const incomplete = [...highlight.querySelectorAll(".token-string")].map(node => node.textContent);
                editor.value = 'let f = func (double: x) -> double { return x + 1.5; };';
                editor.dispatchEvent(new Event("input", { bubbles: true }));
                const functionTokens = [...highlight.querySelectorAll("span")].map(node => [node.className, node.textContent]);
                const code = Array.from({length: 100}, (_, i) => "let item" + i + " = 1234567890; " + "x".repeat(300)).join("\\n");
                editor.value = code;
                editor.dispatchEvent(new Event("input", { bubbles: true }));
                editor.scrollTop = editor.scrollHeight;
                editor.scrollLeft = editor.scrollWidth;
                editor.dispatchEvent(new Event("scroll"));
                const scroll = [editor.scrollTop, highlight.scrollTop, editor.scrollLeft, highlight.scrollLeft, document.querySelector("#line-numbers").scrollTop];
                editor.value = "let f = func (int: n) -> int { return n + 1; }; print(f(41));";
                editor.dispatchEvent(new Event("input", { bubbles: true }));
                run.click();
                while (run.disabled) await new Promise(resolve => setTimeout(resolve, 50));
                const execution = output.textContent;
                editor.value = 'import "String"; print(strlen("あ"));';
                editor.dispatchEvent(new Event("input", { bubbles: true }));
                run.click();
                while (run.disabled) await new Promise(resolve => setTimeout(resolve, 50));
                const nativeExecution = output.textContent;
                editor.value = "";
                editor.dispatchEvent(new Event("input", { bubbles: true }));
                return {source, original, tokens, hasHtml, incomplete, functionTokens, scroll, execution, nativeExecution};
            })()`, true);
            assert.equal(result.original, result.source + "\n");
            assert(result.tokens.some(([kind, text]) => kind === "token-keyword" && text === "let"));
            assert(result.tokens.some(([kind, text]) => kind === "token-variable" && text === "名前"));
            assert(result.tokens.some(([kind, text]) => kind === "token-number" && text === "12"));
            assert(result.tokens.some(([kind, text]) => kind === "token-function" && text === "print"));
            assert(result.tokens.some(([kind, text]) => kind === "token-string" && text === '"let \\"x\\" <b>"'));
            assert(!result.hasHtml);
            assert.deepEqual(result.incomplete, ['"unfinished let']);
            assert(result.functionTokens.some(([kind, text]) => kind === "token-keyword" && text === "func"));
            assert(result.functionTokens.some(([kind, text]) => kind === "token-keyword" && text === "return"));
            assert(result.functionTokens.some(([kind, text]) => kind === "token-number" && text === "1.5"));
            assert(result.functionTokens.some(([kind, text]) => kind === "token-operator" && text === "->"));
            assert(result.scroll[0] > 0 && result.scroll[2] > 0);
            assert.deepEqual([result.scroll[1], result.scroll[3]], [result.scroll[0], result.scroll[2]]);
            assert.equal(result.scroll[4], result.scroll[0]);
            assert.match(result.execution, /42/);
            assert.equal(result.nativeExecution, "3\n");
            console.log("Syntax highlighting and editor integration passed.");
            app.exit(0);
        } catch (error) {
            console.error(error);
            app.exit(1);
        }
    });
});

require("..\\..\\dist\\app\\main.js");
