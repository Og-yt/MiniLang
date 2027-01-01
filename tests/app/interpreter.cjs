const assert = require("node:assert/strict");
const childProcess = require("node:child_process");
const { formatOutput, runSource } = require("../../dist/app/interpreter.js");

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
    'import "String"; print(strlen("あ")); print(strcmp("a\\0x", "a\\0y")); print(strcat("a\\0", "b")); print(strrchr("banana", 97));',
    "3\n0\na\0b\n5\n"
);
expectOutput(
    'import "String"; print(strlen("")); print(strlen("\\0ignored")); print(strlen("\\r\\nあ"));',
    "0\n0\n5\n"
);
expectOutput(
    'import "String"; print(strlen("before\\0' + "x".repeat(100000) + '"));',
    "6\n"
);
expectOutput(
    'import "String"; print(strlen("' + "x".repeat(4096) + '\\0tail"));',
    "4096\n"
);
{
    const original = childProcess.spawnSync;
    try {
        childProcess.spawnSync = () => ({ error: new Error("native executable unavailable") });
        expectError(
            'import "String"; print(strlen("x"));',
            "Error: could not run native runtime: native executable unavailable"
        );
        childProcess.spawnSync = () => ({ status: 0, stdout: "not a length\n", stderr: "" });
        expectError(
            'import "String"; print(strlen("x"));',
            "Error: invalid native runtime output"
        );
        childProcess.spawnSync = () => ({ status: 0, stdout: '[["int","9223372036854775808"]]', stderr: "" });
        expectError(
            "print(1);",
            "Error: invalid native runtime output"
        );
        childProcess.spawnSync = () => ({ status: 1, stdout: "", stderr: "native failure\n" });
        expectError(
            'import "String"; print(strlen("x"));',
            "native failure"
        );
        childProcess.spawnSync = () => ({ error: Object.assign(new Error("timed out"), { code: "ETIMEDOUT" }) });
        expectError(
            "print(1);",
            "Runtime error: execution exceeded 30 seconds"
        );
        childProcess.spawnSync = () => ({ error: Object.assign(new Error("buffer full"), { code: "ENOBUFS" }) });
        expectError(
            "print(1);",
            "Runtime error: output exceeds 1 MiB limit"
        );
    } finally {
        childProcess.spawnSync = original;
    }
}
expectOutput(
    'import "String"; print(strrev("ab"));',
    "ba\n"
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
expectOutput("print(9223372036854775807); print(-9223372036854775808);", "9223372036854775807\n-9223372036854775808\n");
expectError("print(9223372036854775808);", "Runtime error: integer overflow");
expectError("print(9223372036854775807 + 1);", "Runtime error: integer overflow");
expectError("print(-9223372036854775808 / -1);", "Runtime error: integer overflow");
expectError("print(-9223372036854775808 - 1);", "Runtime error: integer overflow");
expectError('if (false) { print(' + "9".repeat(400) + '.0); }',
    "Syntax error: could not parse the program");
expectError(null, "Error: source must be a string");
expectOutput(" ".repeat(16 * 1024 * 1024), "");
expectError(" ".repeat(16 * 1024 * 1024 + 1), "Error: source exceeds 16 MiB limit");
expectOutput('import "String"; print("' + "x".repeat(1024 * 1024 - 1) + '");',
    "x".repeat(1024 * 1024 - 1) + "\n");
expectError('import "String"; print("' + "x".repeat(1024 * 1024) + '");',
    "Runtime error: output exceeds 1 MiB limit");
expectError('import "String"; let s = "x"; for (let i = 0; i < 30; i = i + 1) { s = strcat(s, s); }',
    "Error: memory limit exceeded");
expectOutput('import "String"; let s = "x"; for (let i = 0; i < 26; i = i + 1) { s = strcat(s, s); } print(strlen(s));',
    "67108864\n");
expectOutput('import "String"; let s = "x"; for (let i = 0; i < 10000; i = i + 1) { s = strcat("a", "b"); } print(s);',
    "ab\n");
expectOutput(
    'let a = func () -> int { return 1; }; let b = a; print(a == b); a = func () -> int { return 1; }; print(a == b);',
    "True\nFalse\n"
);
expectOutput(
    'import "String"; print(strrchr("az", 128512)); print(strrev("a\\0b"));',
    "-1\nb\0a\n"
);
expectOutput(
    `typedef struct { int x; int y; } Point;
     Point origin = {0, 0};
     Point point = {3, 4};
     point.y = point.x + point.y;
     print(origin); print(point.x); print(point);`,
    "Point { x: 0, y: 0 }\n3\nPoint { x: 3, y: 7 }\n"
);
expectOutput(
    'typedef struct { int value; } Number; Number first = {1}; Number second = first; second.value = 2; print(first.value); print(second.value);',
    "1\n2\n"
);
expectOutput(
    'typedef struct { bool active; double scale; } Settings; Settings s = {true, 1.5}; print(s.active); print(s.scale);',
    "True\n1.5\n"
);
expectOutput(
    'import "String"; typedef struct { string name; bool enabled; } Config; Config c = {"worker", true}; print(c); print(c.name);',
    "Config { name: worker, enabled: True }\nworker\n"
);
expectOutput(
    `class MainClass {
         initialize {
             int a; // Line comments work in field declarations.
             bool active;
             double scale;
             string name;
             /* Block comments are also ignored. */
         }
     }
     MainClass first = MainClass();
     MainClass second = first;
     second.a = 42;
     second.active = true;
     second.scale = 1.5;
     print(first.a); print(first.active); print(first.scale); print(first.name); print(first);`,
    "42\nTrue\n1.5\n\nMainClass { a: 42, active: True, scale: 1.5, name:  }\n"
);
expectOutput(
    'class Empty { initialize {} } Empty item = Empty(); print(item);',
    "Empty {  }\n"
);
expectOutput(
    `class Counter {
        private {
            initialize { int value; }
            let read = func () -> int { return this.value; };
        }
        public {
            initialize { int other; }
            let set = func (int: x) -> int { this.value = x; return this.read(); };
            let get = func () -> int { return this.read(); };
        }
    }
    Counter c = Counter(); c.set(7); c.other = 3;
    print(c.get()); print(c.other); print(c);`,
    "7\n3\nCounter { other: 3 }\n"
);
expectOutput(
    "class Box { private { initialize { int hidden; } } } Box b = Box(); print(b);",
    "Box {  }\n"
);
expectOutput(
    `class Box {
        private { initialize { int hidden; } }
        public { let inspect = func () -> int {
            Box other = Box(); other.hidden = 9; return other.hidden;
        }; }
    } Box b = Box(); print(b.inspect());`,
    "9\n"
);
for (const [expression, error] of [
    ["print(c.value);", "field 'value' is private"],
    ["c.value = 1;", "field 'value' is private"],
    ["c.read();", "method 'read' is private"]
]) {
    expectError(
        `class Counter { private { initialize { int value; }
            let read = func () -> int { return this.value; }; } }
         Counter c = Counter(); ${expression}`,
        `Runtime error: ${error}`
    );
}
expectError(
    `class Counter { private { initialize { int value; } } }
     class Other { public { let read = func () -> int {
         Counter c = Counter(); return c.value;
     }; } }
     Other other = Other(); print(other.read());`,
    "Runtime error: field 'value' is private"
);
expectError(
    "class C { public { let f = func (int: this) -> int { return this; }; } }",
    "Compile error: method parameter cannot be named 'this'"
);
expectError(
    "class C { private { initialize { int x; } } public { let x = func () -> int { return 0; }; } }",
    "Compile error: duplicate member 'x' in type 'C'"
);
expectError(
    "class C { public { let f = func (int: x) -> int { return x; }; } } C c = C(); print(c.f());",
    "Runtime error: function 'f' expects 1 arguments"
);
expectError(
    'class MainClass { initialize { int a; } } MainClass item = MainClass(1);',
    "Runtime error: class 'MainClass' takes no constructor arguments"
);
expectError(
    'class MainClass { int a; }',
    "Syntax error: could not parse the program"
);
expectError(
    'typedef struct { int value; } Number; Number n = {true};',
    "Runtime error: field 'value' must be int"
);
expectError(
    'typedef struct { int value; } Number; Number n = {1}; print(n.missing);',
    "Runtime error: struct has no field 'missing'"
);
console.log("MiniLang interpreter tests passed.");
