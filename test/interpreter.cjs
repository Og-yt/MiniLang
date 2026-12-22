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
expectOutput(
    'let add = func (int: a, int: b) -> int { if (a > 0) { return a + b; } return 0; }; print(add(2, 3)); print(add(0, 3));',
    "5\n0\n"
);
expectOutput(
    'import "String"; let echo = func (string: text) -> string { return text; }; let twice = func (double: n) -> double { return n * 2.0; }; print(echo("hello")); print(twice(1.25));',
    "hello\n2.5\n"
);
expectOutput(
    'let f = func (int: x) -> int { while (true) { print(x); return x; } }; print(f(2)); print(f(3));',
    "2\n2\n3\n3\n"
);
expectOutput(
    'let f = func () -> int { for (let i = 0; i < 3; i = i + 1) { if (i == 1) { return i; } } return 9; }; print(f());',
    "1\n"
);
expectOutput(
    'let f = func () -> int { let local = func () -> int { return 7; }; return local(); }; print(f());',
    "7\n"
);
expectError(
    'let f = func (int: x) -> int { return x; }; print(f());',
    "Runtime error: function 'f' expects 1 arguments"
);
expectError(
    'let f = func (double: x) -> double { return x; }; print(f(1));',
    "Runtime error: argument 'x' must be double"
);
expectError(
    'let f = func () -> double { return 1; }; print(f());',
    "Runtime error: function 'f' must return double"
);
expectError(
    'let f = func () -> int { print(1); }; print(f());',
    "Runtime error: function 'f' did not return a value"
);
expectError(
    'let f = func () -> string { return "hidden"; };',
    'Compile error: String requires import "String"'
);
expectError(
    'let n = 1; print(n());',
    "Runtime error: 'n' is not a function"
);
expectError(
    'print(1.0 + 1);',
    "Runtime error: invalid operands for Add"
);
expectError(
    'let x = 1; let f = func () -> int { return x; }; print(f());',
    "Runtime error: undefined variable 'x'"
);
expectError(
    'return 1;',
    "Syntax error: could not parse the program"
);
expectError(
    'let f = func (int: x, string: x) -> int { return 1; };',
    "Syntax error: could not parse the program"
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
