const assert = require("node:assert/strict");
const { spawnSync } = require("node:child_process");
const fs = require("node:fs");
const path = require("node:path");

const compiler = process.argv[2];
if (!compiler) {
    console.error("Usage: node test\\parser.cjs <codegen executable>");
    process.exit(1);
}

function run(input, args = ["--parse"]) {
    const result = spawnSync(compiler, args, { input, encoding: "utf8", maxBuffer: 8 * 1024 * 1024 });
    if (result.error) throw result.error;
    return result;
}

function parse(source) {
    const result = run(source);
    assert.equal(result.status, 0, result.stderr);
    assert.equal(result.stderr, "");
    return JSON.parse(result.stdout);
}

function invalid(source, message = "Syntax error: could not parse the program\n") {
    const result = run(source);
    assert.equal(result.status, 1, source.toString());
    assert.equal(result.stdout, "");
    assert.equal(result.stderr.replace(/\r\n/g, "\n"), message);
}

const arithmetic = parse("int total = 123456789012345678901234567890 + 2 * -3; print(total);");
assert.equal(arithmetic.kind, "program");
assert.deepEqual(arithmetic.children.map(node => node.kind), ["declare", "print"]);
assert.equal(arithmetic.children[0].value, "total");
const sum = arithmetic.children[0].children[0];
assert.equal(sum.value, "Add");
assert.equal(sum.children[0].value, "123456789012345678901234567890");
assert.equal(sum.children[1].value, "Multiply");
assert.equal(sum.children[1].children[1].value, "Negate");

const increments = parse("int i = 1; print(i++); print(++i); print(i--); print(--i);");
assert.equal(increments.children.map(node => node.kind).join(","), "declare,print,print,print,print");
assert.equal(increments.children[1].children[0].value, "PostIncrement");
assert.equal(increments.children[2].children[0].value, "PreIncrement");
assert.equal(increments.children[3].children[0].value, "PostDecrement");
assert.equal(increments.children[4].children[0].value, "PreDecrement");

const source = [
    'import "Array"; import "String"',
    'Array<double> values = [1, 2]; values[0] = len(values);',
    'for (int i = 0; i < 2; i = i + 1) {',
    '  if (true && !false) { print(strcat("a\\0" "", "b")); }',
    '  else { print(strrchr("x", 120)); }',
    '}',
    'while (false) { print(strcmp("a", strrev("b"))); }'
].join("\n");
const program = parse(source);
assert.deepEqual(program.children.map(node => node.kind),
    ["import", "import", "arrayDeclare", "arrayAssign", "for", "while"]);
const loop = program.children[4];
assert.deepEqual(loop.children.map(node => node.kind), ["declare", "binary", "assign", "block"]);
const conditional = loop.children[3].children[0];
assert.deepEqual(conditional.children.map(node => node.kind), ["binary", "block", "block"]);
const concat = conditional.children[1].children[0].children[0];
assert.equal(concat.kind, "stringConcat");
assert.equal(concat.children[0].value, "a\0");
assert.equal(parse('import "String"; print("" "");').children[1].children[0].value, "");

const fn = parse('let add = func (int: a, double: b) -> double { if (true) { return b; } return 2.5; }; print(add(1, 2.5));');
const definition = fn.children[0].children[0];
assert.equal(definition.kind, "function");
assert.deepEqual(definition.children.map(child => child.kind), ["parameters", "type", "block"]);
assert.deepEqual(definition.children[0].children.map(parameter => [parameter.value, parameter.children[0].value]),
    [["a", "int"], ["b", "double"]]);
assert.equal(definition.children[1].value, "double");
assert.equal(definition.children[2].children[1].children[0].kind, "double");
assert.equal(fn.children[1].children[0].kind, "call");
assert.equal(fn.children[1].children[0].value, "add");

const access = parse(`class C {
    private { initialize { int x; } let get = func () -> int { return this.x; }; }
    public { initialize { int y; } }
} C c = C(); print(c.get());`);
const classNode = access.children[0];
assert.deepEqual(classNode.children[0].children.map(field => field.children.map(child => child.kind)),
    [["type", "private"], ["type"]]);
assert.deepEqual(classNode.children[1].children.map(child => child.kind), ["function", "private"]);
assert.equal(access.children[2].children[0].kind, "methodCall");
for (const text of [
    "class C { private initialize { int x; } }",
    "class C { private { initialize { int x; }",
    "class C { private { public { initialize { int x; } } } }",
    "class C { protected { initialize { int x; } } }"
]) invalid(text);

const unicode = parse("\ufefflet 変数𞥑 = 7; print(変数𞥑);");
assert.equal(unicode.children[0].value, "変数𞥑");
assert.equal(unicode.children[1].children[0].value, "変数𞥑");
assert.equal(parse("while = 1;").children[0].kind, "assign");
assert.equal(parse("print(" + "9".repeat(5000) + ");").children[0].children[0].value.length, 5000);
assert.equal(parse('print("' + "a".repeat(5000) + '");').children[0].children[0].value.length, 5000);

for (const filename of ["array.mini", "demo.mini", "factorial.mini"]) {
    const text = fs.readFileSync(path.join(__dirname, "..", "..", "examples", filename), "utf8");
    assert.equal(parse(text).kind, "program");
}

for (const text of [
    "print(1", "for (", "let x = ;", "print(1); @", "print(\"\\q\");",
    "import \"Array\"; Array<int> x = [1,];", "let  = 1;", "print(1) trailing",
    "return 1;", "let f = func (int: x, string: x) -> int { return 1; };",
    "let f = func (bool: x) -> int { return 1; };", "let f = func () -> int { return; };"
]) invalid(text);
invalid(Buffer.from([0x70, 0x72, 0x69, 0x6e, 0x74, 0x28, 0xff, 0x29, 0x3b]));
invalid("while (true { print(1); }", "Syntax error: invalid while statement\n");
invalid("while (true) { print(1);", "Syntax error: invalid while statement\n");
invalid("print(" + "(".repeat(5000) + "1" + ")".repeat(5000) + ");",
    "Error: source nesting is too deep\n");
invalid("while (" + "!".repeat(5000) + "true) {}",
    "Error: source nesting is too deep\n");
invalid("if (true) {".repeat(500) + "print(1);" + "}".repeat(500),
    "Error: source nesting is too deep\n");
const longChain = run("print(" + Array(30000).fill("1").join("+") + ");");
assert.equal(longChain.status, 0, longChain.stderr);
let chain = JSON.parse(longChain.stdout).children[0].children[0];
let operators = 0;
while (chain.kind === "binary") {
    operators++;
    chain = chain.children[0];
}
assert.equal(operators, 29999);

const legacy = run('{"type":"NumberLiteral","value":42}', []);
assert.equal(legacy.status, 0);
assert.match(legacy.stdout, /mov w0, #42/);
for (const [operator, instruction] of [
    ["+", "add"], ["-", "sub"], ["*", "mul"], ["/", "sdiv"], ["%", "srem"],
    ["|", "orr"], ["&", "and"], ["^", "eor"], ["~", "mvn"],
    ["<<", "lsl"], [">>", "lsr"], ["|/2|", "fsqrt"], ["|!|", "fabs"],
    ["|/3|", "fcbrt"], ["|l|", "flog"], ["|l2|", "flog2"],
    ["|l10|", "flog10"], ["|e|", "fexp"]
]) {
    const result = run(JSON.stringify({
        operator,
        left: { type: "NumberLiteral", value: 2 },
        right: { type: "NumberLiteral", value: 3 }
    }), []);
    assert.equal(result.status, 0, `${operator}: ${result.stderr}`);
    assert.match(result.stdout, new RegExp(`\\n    ${instruction} w0,`), operator);
}
console.log("MiniLang parser tests passed.");
