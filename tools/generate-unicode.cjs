const fs = require("node:fs");
const path = require("node:path");

function ranges(pattern) {
    const result = [];
    let start = -1;
    for (let codepoint = 0; codepoint <= 0x110000; codepoint++) {
        const matches = codepoint < 0x110000 && pattern.test(String.fromCodePoint(codepoint));
        if (matches && start < 0) start = codepoint;
        if (!matches && start >= 0) {
            result.push([start, codepoint - 1]);
            start = -1;
        }
    }
    return result;
}

function table(name, pattern) {
    return `static const UnicodeRange ${name}[] = {\n` +
        ranges(pattern).map(([start, end]) =>
            `    {0x${start.toString(16)}, 0x${end.toString(16)}},`).join("\n") +
        "\n};\n";
}

const output = `/* Generated with Unicode ${process.versions.unicode}; run node tools\\generate-unicode.cjs. */\n` +
    table("unicode_letters", /^\p{L}$/u) +
    table("unicode_numbers", /^\p{N}$/u);
fs.writeFileSync(path.join(__dirname, "..", "src", "frontend", "legacy", "unicode_categories.h"), output);
