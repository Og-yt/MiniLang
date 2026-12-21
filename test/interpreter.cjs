const assert = require("node:assert/strict");
const { formatOutput, runSource } = require("../interpreter.js");

function expectOutput(source, expected) {
    assert.equal(formatOutput(runSource(source)), expected);
}

function expectError(source, expected) {
    assert.throws(() => runSource(source), error => error.message === expected);
}

expectOutput(
    "let count = 5; let total = 1; while (count > 1) { total = total * count; count = count - 1; } print(total);",
    "120\n"
);
expectOutput(
    "for (int i = 0; i < 3; i = i + 1) { print(i); } print(i);",
    "0\n1\n2\n3\n"
);
expectOutput(
    "if (false) { print(missing); } else { print(7); }",
    "7\n"
);
expectOutput(
    'import "String"; let text = "a\\0ignored"; print(strlen(text)); print(text);',
    "1\na\0ignored\n"
);
expectOutput(
    "if (3 < 4 && !false) { print(2 + 3 * 4); } else { print(0); }",
    "14\n"
);
expectOutput(
    'import "Array"; Array<int> values = [5, 3, 1]; values[1] = values[0] + 2; print(values); print(len(values));',
    "[5,7,1]\n3\n"
);
expectOutput(
    'import "String"; print(strlen("あ😀")); print(strcmp("a\\0x", "a\\0y")); print(strcat("a\\0", "b")); print(strrchr("banana", 97));',
    "7\n0\na\0b\n5\n"
);
expectOutput(
    'import "String"; print(strrev("a😀b"));',
    "b😀a\n"
);
expectOutput(
    'import "String"; print("Hello " "World");',
    "Hello World\n"
);
expectError(
    'Array<int> values = [1];',
    'Compile error: Array requires import "Array"'
);
expectError(
    'print("text");',
    'Compile error: String requires import "String"'
);
expectError(
    'import "Missing"; print(1);',
    "Compile error: unknown module 'Missing'"
);
expectError(
    'import "String"; print(1 / 0);',
    "Runtime error: division by zero"
);
expectError(
    'import "Array"; Array<int> values = [1]; print(values[1]);',
    "Runtime error: array index 1 is out of range (length 1)"
);
expectError(
    'import "Array"; Array<int> values = [1, true];',
    "Runtime error: Array<int> elements must be integers"
);
expectError(
    'import "String"; print(strlen(1));',
    "Runtime error: strlen expects a string"
);
expectError(
    "let value = 1; let value = missing;",
    "Runtime error: undefined variable 'missing'"
);
expectError(
    "let i = 0; while (i < 2) { let repeated = i; i = i + 1; }",
    "Runtime error: variable 'repeated' is already declared"
);
expectError(
    "while (true { print(1); }",
    "Syntax error: invalid while statement"
);

console.log("MiniLang interpreter tests passed.");
