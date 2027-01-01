const assert = require("node:assert/strict");
const fs = require("node:fs");
const { DesignError, generateDesignDocument } = require("../../dist/app/design.js");

const example = fs.readFileSync("examples/architecture.mini", "utf8");
const exampleDocument = generateDesignDocument(example);
assert.match(exampleDocument, /^# MiniLang Editor$/m);
assert.match(exampleDocument, /\| Renderer \|.*\| Preload \|/);

const source = `
design "MiniLang Editor" {
    module "Renderer" {
        responsibility "編集画面を担当する";
        depends_on "Main";
    }
    module "Main" {
        responsibility "実行 | 保存を担当する";
    }
}
`;

assert.equal(
    generateDesignDocument(source),
    [
        "# MiniLang Editor",
        "",
        "## モジュール",
        "",
        "| モジュール | 責務 | 依存先 |",
        "| --- | --- | --- |",
        "| Renderer | 編集画面を担当する | Main |",
        "| Main | 実行 \\| 保存を担当する | なし |",
        ""
    ].join("\n")
);

const invalidDesigns = [
    ['design "Empty" {}', "at least one module"],
    ['design "No responsibility" { module "A" {} }', "must have a non-empty responsibility"],
    [
        'design "Duplicate" { module "A" { responsibility "one"; } module "A" { responsibility "two"; } }',
        "duplicate module 'A'"
    ],
    [
        'design "Unknown dependency" { module "A" { responsibility "one"; depends_on "B"; } }',
        "depends on unknown module 'B'"
    ],
    [
        'design "Self dependency" { module "A" { responsibility "one"; depends_on "A"; } }',
        "cannot depend on itself"
    ],
    ['design "Trailing" { module "A" { responsibility "one"; } } junk', "unexpected content"]
];

for (const [invalidSource, expected] of invalidDesigns) {
    assert.throws(
        () => generateDesignDocument(invalidSource),
        error => error instanceof DesignError && error.message.includes(expected)
    );
}

console.log("MiniLang design tests passed.");
