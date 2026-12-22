export class MiniLangError extends Error {
    constructor(message: string) {
        super(message);
        this.name = "MiniLangError";
    }
}

export type Value =
    | { kind: "int"; value: bigint }
    | { kind: "double"; value: number }
    | { kind: "bool"; value: boolean }
    | { kind: "string"; value: string }
    | { kind: "array"; value: bigint[] }
    | { kind: "function"; parameters: Parameter[]; returnType: FunctionType; body: Statement[] };

type Token =
    | { kind: "identifier" | "integer" | "double" | "symbol" | "eof"; text: string }
    | { kind: "string"; text: string; value: string };

type FunctionType = "int" | "double" | "string";
interface Parameter {
    name: string;
    type: FunctionType;
}

type Expression =
    | { kind: "literal"; value: Value }
    | { kind: "variable"; name: string }
    | { kind: "function"; parameters: Parameter[]; returnType: FunctionType; body: Statement[] }
    | { kind: "call"; name: string; arguments: Expression[] }
    | { kind: "index"; array: Expression; position: Expression }
    | { kind: "length"; value: Expression }
    | { kind: "stringLength"; value: Expression }
    | { kind: "stringCompare"; left: Expression; right: Expression }
    | { kind: "stringConcat"; left: Expression; right: Expression }
    | { kind: "stringReverseCharacter"; value: Expression; character: Expression }
    | { kind: "stringReverse"; value: Expression }
    | { kind: "unary"; operator: "Negate" | "Not"; value: Expression }
    | { kind: "binary"; operator: BinaryOperator; left: Expression; right: Expression };

type BinaryOperator =
    | "Add" | "Subtract" | "Multiply" | "Divide"
    | "Equal" | "NotEqual" | "Less" | "LessEqual" | "Greater" | "GreaterEqual"
    | "And" | "Or";

type Statement =
    | { kind: "declare"; name: string; value: Expression }
    | { kind: "assign"; name: string; value: Expression }
    | { kind: "arrayDeclare"; name: string; values: Expression[] }
    | { kind: "arrayAssign"; name: string; position: Expression; value: Expression }
    | { kind: "print"; value: Expression }
    | { kind: "return"; value: Expression }
    | { kind: "if"; condition: Expression; yes: Statement[]; no: Statement[] }
    | { kind: "while"; condition: Expression; body: Statement[] }
    | { kind: "for"; initial: Statement; condition: Expression; update: Statement; body: Statement[] };

interface ParsedProgram {
    imports: string[];
    statements: Statement[];
}

function syntaxError(): never {
    throw new MiniLangError("Syntax error: could not parse the program");
}

function tokenize(source: string): Token[] {
    const tokens: Token[] = [];
    let position = 0;
    const operators = ["==", "!=", "<=", ">=", "&&", "||", "->"];
    const symbols = "+-*/=!<>(){}[],;:";

    while (position < source.length) {
        const character = String.fromCodePoint(source.codePointAt(position)!);
        if (/\s/u.test(character)) {
            position += character.length;
            continue;
        }

        const rest = source.slice(position);
        const identifier = /^[\p{L}_][\p{L}\p{N}_]*/u.exec(rest);
        if (identifier) {
            tokens.push({ kind: "identifier", text: identifier[0] });
            position += identifier[0].length;
            continue;
        }

        const number = /^[0-9]+(?:\.[0-9]+)?/.exec(rest);
        if (number) {
            tokens.push({ kind: number[0].includes(".") ? "double" : "integer", text: number[0] });
            position += number[0].length;
            continue;
        }

        if (character === "\"") {
            const start = position++;
            let value = "";
            let closed = false;
            while (position < source.length) {
                const current = String.fromCodePoint(source.codePointAt(position)!);
                if (current === "\"") {
                    position++;
                    closed = true;
                    break;
                }
                if (current === "\n" || current === "\r") syntaxError();
                if (current === "\\") {
                    position++;
                    if (position >= source.length) syntaxError();
                    const escaped = source[position++];
                    switch (escaped) {
                        case "\"": value += "\""; break;
                        case "\\": value += "\\"; break;
                        case "n": value += "\n"; break;
                        case "r": value += "\r"; break;
                        case "t": value += "\t"; break;
                        case "0": value += "\0"; break;
                        default: syntaxError();
                    }
                    continue;
                }
                value += current;
                position += current.length;
            }
            if (!closed) syntaxError();
            tokens.push({ kind: "string", text: source.slice(start, position), value });
            continue;
        }

        const operator = operators.find(candidate => rest.startsWith(candidate));
        if (operator) {
            tokens.push({ kind: "symbol", text: operator });
            position += operator.length;
            continue;
        }
        if (symbols.includes(character)) {
            tokens.push({ kind: "symbol", text: character });
            position += character.length;
            continue;
        }
        syntaxError();
    }

    tokens.push({ kind: "eof", text: "" });
    return tokens;
}

class Parser {
    private position = 0;
    private functionDepth = 0;

    constructor(private readonly tokens: Token[]) {}

    parseProgram(): ParsedProgram {
        const imports: string[] = [];
        while (this.at("import")) {
            this.position++;
            const module = this.peek();
            if (module.kind !== "string") syntaxError();
            imports.push(module.value);
            this.position++;
            if (this.at(";")) this.position++;
        }

        const statements: Statement[] = [];
        while (this.peek().kind !== "eof") statements.push(this.parseStatement());
        return { imports, statements };
    }

    private peek(offset = 0): Token {
        return this.tokens[Math.min(this.position + offset, this.tokens.length - 1)];
    }

    private at(text: string): boolean {
        return this.peek().text === text;
    }

    private expect(text: string): void {
        if (!this.at(text)) syntaxError();
        this.position++;
    }

    private identifier(): string {
        const token = this.peek();
        if (token.kind !== "identifier") syntaxError();
        this.position++;
        return token.text;
    }

    private parseStatement(): Statement {
        if (this.at("return") && this.peek(1).text !== "=") {
            if (!this.functionDepth) syntaxError();
            this.position++;
            const value = this.parseExpression();
            this.expect(";");
            return { kind: "return", value };
        }
        if (this.at("let") || this.at("int") || this.at("string") || this.at("double")) return this.parseDeclaration();
        if (this.at("Array") && this.peek(1).text === "<") return this.parseArrayDeclaration();
        if (this.at("print")) {
            this.position++;
            this.expect("(");
            const value = this.parseExpression();
            this.expect(")");
            this.expect(";");
            return { kind: "print", value };
        }
        if (this.at("if")) {
            this.position++;
            this.expect("(");
            const condition = this.parseExpression();
            this.expect(")");
            const yes = this.parseBlock();
            const no = this.at("else") ? (this.position++, this.parseBlock()) : [];
            return { kind: "if", condition, yes, no };
        }
        if (this.at("while") && this.peek(1).text !== "=") return this.parseWhile();
        if (this.at("for")) return this.parseFor();
        return this.parseAssignment(true);
    }

    private parseDeclaration(): Statement {
        this.position++;
        const name = this.identifier();
        this.expect("=");
        const value = this.parseExpression();
        this.expect(";");
        return { kind: "declare", name, value };
    }

    private parseArrayDeclaration(): Statement {
        this.expect("Array");
        this.expect("<");
        if (!["int", "double", "string"].includes(this.identifier())) syntaxError();
        this.expect(">");
        const name = this.identifier();
        this.expect("=");
        this.expect("[");
        const values: Expression[] = [];
        if (!this.at("]")) {
            values.push(this.parseExpression());
            while (this.at(",")) {
                this.position++;
                values.push(this.parseExpression());
            }
        }
        this.expect("]");
        this.expect(";");
        return { kind: "arrayDeclare", name, values };
    }

    private parseAssignment(semicolon: boolean): Statement {
        const name = this.identifier();
        if (this.at("[")) {
            this.position++;
            const position = this.parseExpression();
            this.expect("]");
            this.expect("=");
            const value = this.parseExpression();
            if (semicolon) this.expect(";");
            return { kind: "arrayAssign", name, position, value };
        }
        this.expect("=");
        const value = this.parseExpression();
        if (semicolon) this.expect(";");
        return { kind: "assign", name, value };
    }

    private parseWhile(): Statement {
        this.expect("while");
        let condition: Expression;
        try {
            this.expect("(");
            condition = this.parseExpression();
            this.expect(")");
        } catch (error) {
            if (!(error instanceof MiniLangError) ||
                error.message !== "Syntax error: could not parse the program") {
                throw error;
            }
            throw new MiniLangError("Syntax error: invalid while statement");
        }
        if (!this.at("{")) throw new MiniLangError("Syntax error: invalid while statement");
        this.position++;
        const body: Statement[] = [];
        while (!this.at("}")) {
            if (this.peek().kind === "eof") {
                throw new MiniLangError("Syntax error: invalid while statement");
            }
            body.push(this.parseStatement());
        }
        this.position++;
        return { kind: "while", condition, body };
    }

    private parseFor(): Statement {
        this.expect("for");
        this.expect("(");
        const initial = this.at("Array") && this.peek(1).text === "<"
            ? this.parseArrayDeclaration()
            : this.parseDeclaration();
        const condition = this.parseExpression();
        this.expect(";");
        const update = this.parseAssignment(false);
        this.expect(")");
        const body = this.parseBlock();
        return { kind: "for", initial, condition, update, body };
    }

    private parseBlock(): Statement[] {
        this.expect("{");
        const statements: Statement[] = [];
        while (!this.at("}")) {
            if (this.peek().kind === "eof") syntaxError();
            statements.push(this.parseStatement());
        }
        this.position++;
        return statements;
    }

    private parseExpression(): Expression {
        return this.parseChain(() => this.parseConjunction(), "||", "Or");
    }

    private parseConjunction(): Expression {
        return this.parseChain(() => this.parseComparison(), "&&", "And");
    }

    private parseChain(next: () => Expression, symbol: string, operator: BinaryOperator): Expression {
        let left = next();
        while (this.at(symbol)) {
            this.position++;
            left = { kind: "binary", operator, left, right: next() };
        }
        return left;
    }

    private parseComparison(): Expression {
        let left = this.parseAdditive();
        const operators: Record<string, BinaryOperator> = {
            "==": "Equal", "!=": "NotEqual", "<": "Less", "<=": "LessEqual",
            ">": "Greater", ">=": "GreaterEqual"
        };
        while (operators[this.peek().text]) {
            const operator = operators[this.peek().text];
            this.position++;
            left = { kind: "binary", operator, left, right: this.parseAdditive() };
        }
        return left;
    }

    private parseAdditive(): Expression {
        let left = this.parseMultiplicative();
        while (this.at("+") || this.at("-")) {
            const operator = this.at("+") ? "Add" : "Subtract";
            this.position++;
            left = { kind: "binary", operator, left, right: this.parseMultiplicative() };
        }
        return left;
    }

    private parseMultiplicative(): Expression {
        let left = this.parseUnary();
        while (this.at("*") || this.at("/")) {
            const operator = this.at("*") ? "Multiply" : "Divide";
            this.position++;
            left = { kind: "binary", operator, left, right: this.parseUnary() };
        }
        return left;
    }

    private parseUnary(): Expression {
        if (this.at("!")) {
            this.position++;
            return { kind: "unary", operator: "Not", value: this.parseUnary() };
        }
        if (this.at("-")) {
            this.position++;
            return { kind: "unary", operator: "Negate", value: this.parseUnary() };
        }
        return this.parseAtom();
    }

    private parseAtom(): Expression {
        const token = this.peek();
        if (token.kind === "integer") {
            this.position++;
            return { kind: "literal", value: { kind: "int", value: BigInt(token.text) } };
        }
        if (token.kind === "double") {
            this.position++;
            const value = Number(token.text);
            if (!Number.isFinite(value)) syntaxError();
            return { kind: "literal", value: { kind: "double", value } };
        }
        if (token.kind === "string") {
            this.position++;
            let value = token.value;
            while (this.peek().kind === "string") {
                const next = this.peek();
                if (next.kind !== "string") break;
                value += next.value;
                this.position++;
            }
            return { kind: "literal", value: { kind: "string", value } };
        }
        if (this.at("true") || this.at("false")) {
            this.position++;
            return { kind: "literal", value: { kind: "bool", value: token.text === "true" } };
        }
        if (token.kind === "identifier") {
            if (token.text === "func" && this.peek(1).text === "(") return this.parseFunction();
            this.position++;
            if (["len", "strlen", "strrev"].includes(token.text)) {
                this.expect("(");
                const value = this.parseExpression();
                this.expect(")");
                if (token.text === "len") return { kind: "length", value };
                if (token.text === "strlen") return { kind: "stringLength", value };
                return { kind: "stringReverse", value };
            }
            if (token.text === "strcmp" || token.text === "strcat" || token.text === "strrchr") {
                this.expect("(");
                const left = this.parseExpression();
                this.expect(",");
                const right = this.parseExpression();
                this.expect(")");
                if (token.text === "strcmp") return { kind: "stringCompare", left, right };
                if (token.text === "strcat") return { kind: "stringConcat", left, right };
                return { kind: "stringReverseCharacter", value: left, character: right };
            }
            if (this.at("(")) {
                this.position++;
                const args: Expression[] = [];
                if (!this.at(")")) {
                    args.push(this.parseExpression());
                    while (this.at(",")) {
                        this.position++;
                        args.push(this.parseExpression());
                    }
                }
                this.expect(")");
                return { kind: "call", name: token.text, arguments: args };
            }
            const variable: Expression = { kind: "variable", name: token.text };
            if (!this.at("[")) return variable;
            this.position++;
            const position = this.parseExpression();
            this.expect("]");
            return { kind: "index", array: variable, position };
        }
        if (this.at("(")) {
            this.position++;
            const value = this.parseExpression();
            this.expect(")");
            return value;
        }
        return syntaxError();
    }

    private parseFunctionType(): FunctionType {
        const type = this.identifier();
        if (type !== "int" && type !== "string" && type !== "double") return syntaxError();
        return type;
    }

    private parseFunction(): Expression {
        this.expect("func");
        this.expect("(");
        const parameters: Parameter[] = [];
        if (!this.at(")")) {
            do {
                const type = this.parseFunctionType();
                this.expect(":");
                const name = this.identifier();
                if (parameters.some(parameter => parameter.name === name)) syntaxError();
                parameters.push({ type, name });
                if (!this.at(",")) break;
                this.position++;
            } while (true);
        }
        this.expect(")");
        this.expect("->");
        const returnType = this.parseFunctionType();
        this.functionDepth++;
        const body = this.parseBlock();
        this.functionDepth--;
        return { kind: "function", parameters, returnType, body };
    }
}

function expressionUsesArray(expression: Expression): boolean {
    switch (expression.kind) {
        case "literal":
        case "variable":
        case "stringLength":
        case "stringCompare":
        case "stringConcat":
        case "stringReverseCharacter":
        case "stringReverse":
            return expression.kind === "stringLength" ? expressionUsesArray(expression.value)
                : expression.kind === "stringCompare" || expression.kind === "stringConcat"
                    ? expressionUsesArray(expression.left) || expressionUsesArray(expression.right)
                    : expression.kind === "stringReverseCharacter"
                        ? expressionUsesArray(expression.value) || expressionUsesArray(expression.character)
                        : expression.kind === "stringReverse" && expressionUsesArray(expression.value);
        case "function":
            return expression.body.some(statementUsesArray);
        case "call":
            return expression.arguments.some(expressionUsesArray);
        case "index":
            return true;
        case "length":
            return true;
        case "unary":
            return expressionUsesArray(expression.value);
        case "binary":
            return expressionUsesArray(expression.left) || expressionUsesArray(expression.right);
    }
}

function expressionUsesString(expression: Expression): boolean {
    switch (expression.kind) {
        case "literal":
            return expression.value.kind === "string";
        case "function":
            return expression.body.some(statementUsesString);
        case "call":
            return expression.arguments.some(expressionUsesString);
        case "variable":
        case "length":
            return expression.kind === "length" && expressionUsesString(expression.value);
        case "index":
            return expressionUsesString(expression.array) || expressionUsesString(expression.position);
        case "stringLength":
        case "stringReverse":
            return true;
        case "stringCompare":
        case "stringConcat":
            return true;
        case "stringReverseCharacter":
            return true;
        case "unary":
            return expressionUsesString(expression.value);
        case "binary":
            return expressionUsesString(expression.left) || expressionUsesString(expression.right);
    }
}

function statementUsesArray(statement: Statement): boolean {
    switch (statement.kind) {
        case "declare":
        case "assign":
        case "print":
        case "return":
            return expressionUsesArray(statement.value);
        case "arrayDeclare":
        case "arrayAssign":
            return true;
        case "if":
            return expressionUsesArray(statement.condition) ||
                statement.yes.some(statementUsesArray) || statement.no.some(statementUsesArray);
        case "while":
            return expressionUsesArray(statement.condition) || statement.body.some(statementUsesArray);
        case "for":
            return statementUsesArray(statement.initial) || expressionUsesArray(statement.condition) ||
                statementUsesArray(statement.update) || statement.body.some(statementUsesArray);
    }
}

function statementUsesString(statement: Statement): boolean {
    switch (statement.kind) {
        case "declare":
        case "assign":
        case "print":
        case "return":
            return expressionUsesString(statement.value);
        case "arrayDeclare":
            return statement.values.some(expressionUsesString);
        case "arrayAssign":
            return expressionUsesString(statement.position) || expressionUsesString(statement.value);
        case "if":
            return expressionUsesString(statement.condition) ||
                statement.yes.some(statementUsesString) || statement.no.some(statementUsesString);
        case "while":
            return expressionUsesString(statement.condition) || statement.body.some(statementUsesString);
        case "for":
            return statementUsesString(statement.initial) || expressionUsesString(statement.condition) ||
                statementUsesString(statement.update) || statement.body.some(statementUsesString);
    }
}

function runtimeError(message: string): never {
    throw new MiniLangError(`Runtime error: ${message}`);
}

function cString(value: string): string {
    const nul = value.indexOf("\0");
    return nul < 0 ? value : value.slice(0, nul);
}

function equalValues(left: Value, right: Value): boolean {
    if (left.kind !== right.kind) return false;
    if (left.kind === "function" || right.kind === "function") return left === right;
    if (left.kind === "array" && right.kind === "array") {
        return left.value.length === right.value.length &&
            left.value.every((item, index) => item === right.value[index]);
    }
    return left.value === right.value;
}

function evaluate(expression: Expression, variables: Map<string, Value>, output: Value[]): Value {
    switch (expression.kind) {
        case "literal":
            return expression.value;
        case "variable": {
            const value = variables.get(expression.name);
            if (value === undefined) runtimeError(`undefined variable '${expression.name}'`);
            return value;
        }
        case "function":
            return { kind: "function", parameters: expression.parameters, returnType: expression.returnType, body: expression.body };
        case "call": {
            const fn = variables.get(expression.name);
            if (fn === undefined) runtimeError(`undefined variable '${expression.name}'`);
            if (fn.kind !== "function") runtimeError(`'${expression.name}' is not a function`);
            if (expression.arguments.length !== fn.parameters.length) {
                runtimeError(`function '${expression.name}' expects ${fn.parameters.length} arguments`);
            }
            const values = expression.arguments.map(argument => evaluate(argument, variables, output));
            const local = new Map<string, Value>();
            for (let i = 0; i < fn.parameters.length; i++) {
                const parameter = fn.parameters[i];
                if (values[i].kind !== parameter.type) {
                    runtimeError(`argument '${parameter.name}' must be ${parameter.type}`);
                }
                local.set(parameter.name, values[i]);
            }
            const result = executeStatements(fn.body, local, output);
            if (result === undefined) runtimeError(`function '${expression.name}' did not return a value`);
            if (result.kind !== fn.returnType) {
                runtimeError(`function '${expression.name}' must return ${fn.returnType}`);
            }
            return result;
        }
        case "index": {
            const array = evaluate(expression.array, variables, output);
            const position = evaluate(expression.position, variables, output);
            if (array.kind !== "array") runtimeError("only arrays can be indexed");
            if (position.kind !== "int") runtimeError("array index must be an integer");
            if (position.value < 0n || position.value >= BigInt(array.value.length)) {
                runtimeError(`array index ${position.value} is out of range (length ${array.value.length})`);
            }
            return { kind: "int", value: array.value[Number(position.value)] };
        }
        case "length": {
            const value = evaluate(expression.value, variables, output);
            if (value.kind !== "array") runtimeError("len expects an array");
            return { kind: "int", value: BigInt(value.value.length) };
        }
        case "stringLength": {
            const value = evaluate(expression.value, variables, output);
            if (value.kind !== "string") runtimeError("strlen expects a string");
            return { kind: "int", value: BigInt(Buffer.byteLength(cString(value.value), "utf8")) };
        }
        case "stringCompare": {
            const left = evaluate(expression.left, variables, output);
            const right = evaluate(expression.right, variables, output);
            if (left.kind !== "string" || right.kind !== "string") {
                runtimeError("strcmp expects two strings");
            }
            const a = Buffer.from(cString(left.value), "utf8");
            const b = Buffer.from(cString(right.value), "utf8");
            const length = Math.min(a.length, b.length);
            for (let i = 0; i < length; i++) {
                if (a[i] !== b[i]) return { kind: "int", value: BigInt(a[i] < b[i] ? -1 : 1) };
            }
            return { kind: "int", value: BigInt(Math.sign(a.length - b.length)) };
        }
        case "stringConcat": {
            const left = evaluate(expression.left, variables, output);
            const right = evaluate(expression.right, variables, output);
            if (left.kind !== "string" || right.kind !== "string") {
                runtimeError("strcat expects two strings");
            }
            return { kind: "string", value: left.value + right.value };
        }
        case "stringReverseCharacter": {
            const value = evaluate(expression.value, variables, output);
            const character = evaluate(expression.character, variables, output);
            if (value.kind !== "string" || character.kind !== "int") {
                runtimeError("strrchr expects a string and an integer");
            }
            const codepoint = character.value;
            if (codepoint < 0n || codepoint > 0x10ffffn ||
                (codepoint >= 0xd800n && codepoint <= 0xdfffn)) {
                runtimeError("strrchr expects a valid Unicode code point");
            }
            const text = cString(value.value);
            if (codepoint === 0n) {
                return { kind: "int", value: BigInt(Buffer.byteLength(text, "utf8")) };
            }
            let offset = 0;
            let last = -1;
            for (const characterValue of text) {
                if (BigInt(characterValue.codePointAt(0)!) === codepoint) last = offset;
                offset += Buffer.byteLength(characterValue, "utf8");
            }
            return { kind: "int", value: BigInt(last) };
        }
        case "stringReverse": {
            const value = evaluate(expression.value, variables, output);
            if (value.kind !== "string") runtimeError("strrev expects a string");
            return { kind: "string", value: [...value.value].reverse().join("") };
        }
        case "unary": {
            const value = evaluate(expression.value, variables, output);
            if (expression.operator === "Negate" && value.kind === "int") {
                return { kind: "int", value: -value.value };
            }
            if (expression.operator === "Negate" && value.kind === "double") {
                return { kind: "double", value: -value.value };
            }
            if (expression.operator === "Not" && value.kind === "bool") {
                return { kind: "bool", value: !value.value };
            }
            runtimeError(`invalid operand for ${expression.operator}`);
        }
        case "binary": {
            const left = evaluate(expression.left, variables, output);
            const right = evaluate(expression.right, variables, output);
            if (expression.operator === "Equal" || expression.operator === "NotEqual") {
                const equal = equalValues(left, right);
                return { kind: "bool", value: expression.operator === "Equal" ? equal : !equal };
            }
            if (left.kind === "int" && right.kind === "int") {
                switch (expression.operator) {
                    case "Add": return { kind: "int", value: left.value + right.value };
                    case "Subtract": return { kind: "int", value: left.value - right.value };
                    case "Multiply": return { kind: "int", value: left.value * right.value };
                    case "Divide":
                        if (right.value === 0n) runtimeError("division by zero");
                        return { kind: "int", value: left.value / right.value };
                    case "Less": return { kind: "bool", value: left.value < right.value };
                    case "LessEqual": return { kind: "bool", value: left.value <= right.value };
                    case "Greater": return { kind: "bool", value: left.value > right.value };
                    case "GreaterEqual": return { kind: "bool", value: left.value >= right.value };
                }
            }
            if (left.kind === "double" && right.kind === "double") {
                switch (expression.operator) {
                    case "Add": return { kind: "double", value: left.value + right.value };
                    case "Subtract": return { kind: "double", value: left.value - right.value };
                    case "Multiply": return { kind: "double", value: left.value * right.value };
                    case "Divide":
                        if (right.value === 0) runtimeError("division by zero");
                        return { kind: "double", value: left.value / right.value };
                    case "Less": return { kind: "bool", value: left.value < right.value };
                    case "LessEqual": return { kind: "bool", value: left.value <= right.value };
                    case "Greater": return { kind: "bool", value: left.value > right.value };
                    case "GreaterEqual": return { kind: "bool", value: left.value >= right.value };
                }
            }
            if (left.kind === "bool" && right.kind === "bool") {
                if (expression.operator === "And") return { kind: "bool", value: left.value && right.value };
                if (expression.operator === "Or") return { kind: "bool", value: left.value || right.value };
            }
            runtimeError(`invalid operands for ${expression.operator}`);
        }
    }
}

function requireBoolean(value: Value): boolean {
    if (value.kind !== "bool") runtimeError("expected a Boolean condition");
    return value.value;
}

function executeStatement(
    statement: Statement,
    variables: Map<string, Value>,
    output: Value[]
): Value | undefined {
    switch (statement.kind) {
        case "declare": {
            const value = evaluate(statement.value, variables, output);
            if (variables.has(statement.name)) {
                runtimeError(`variable '${statement.name}' is already declared`);
            }
            variables.set(statement.name, value);
            return;
        }
        case "assign": {
            const value = evaluate(statement.value, variables, output);
            if (!variables.has(statement.name)) {
                runtimeError(`assignment to undefined variable '${statement.name}'`);
            }
            variables.set(statement.name, value);
            return;
        }
        case "arrayDeclare": {
            const values = statement.values.map(value => evaluate(value, variables, output));
            const integers: bigint[] = [];
            for (const value of values) {
                if (value.kind !== "int") runtimeError("Array<int> elements must be integers");
                integers.push(value.value);
            }
            if (variables.has(statement.name)) {
                runtimeError(`variable '${statement.name}' is already declared`);
            }
            variables.set(statement.name, { kind: "array", value: integers });
            return;
        }
        case "arrayAssign": {
            const position = evaluate(statement.position, variables, output);
            const value = evaluate(statement.value, variables, output);
            const array = variables.get(statement.name);
            if (array === undefined) {
                runtimeError(`assignment to undefined variable '${statement.name}'`);
            }
            if (array.kind !== "array") runtimeError("only arrays can be indexed");
            if (position.kind !== "int") runtimeError("array index must be an integer");
            if (value.kind !== "int") runtimeError("Array<int> elements must be integers");
            if (position.value < 0n || position.value >= BigInt(array.value.length)) {
                runtimeError(`array index ${position.value} is out of range (length ${array.value.length})`);
            }
            const updated = [...array.value];
            updated[Number(position.value)] = value.value;
            variables.set(statement.name, { kind: "array", value: updated });
            return;
        }
        case "print":
            {
                const value = evaluate(statement.value, variables, output);
                if (value.kind === "function") runtimeError("cannot print a function");
                output.push(value);
            }
            return;
        case "return":
            return evaluate(statement.value, variables, output);
        case "if":
            return executeStatements(
                requireBoolean(evaluate(statement.condition, variables, output)) ? statement.yes : statement.no,
                variables,
                output
            );
        case "while":
            while (requireBoolean(evaluate(statement.condition, variables, output))) {
                const result = executeStatements(statement.body, variables, output);
                if (result !== undefined) return result;
            }
            return;
        case "for":
            executeStatement(statement.initial, variables, output);
            while (requireBoolean(evaluate(statement.condition, variables, output))) {
                const result = executeStatements(statement.body, variables, output);
                if (result !== undefined) return result;
                executeStatement(statement.update, variables, output);
            }
            return;
    }
}

function executeStatements(
    statements: Statement[],
    variables: Map<string, Value>,
    output: Value[]
): Value | undefined {
    for (const statement of statements) {
        const result = executeStatement(statement, variables, output);
        if (result !== undefined) return result;
    }
    return undefined;
}

export function runSource(source: string): Value[] {
    const { imports, statements } = new Parser(tokenize(source)).parseProgram();
    for (const name of imports) {
        if (name !== "Array" && name !== "String") {
            throw new MiniLangError(`Compile error: unknown module '${name}'`);
        }
    }
    if (!imports.includes("Array") && statements.some(statementUsesArray)) {
        throw new MiniLangError('Compile error: Array requires import "Array"');
    }
    if (!imports.includes("String") && statements.some(statementUsesString)) {
        throw new MiniLangError('Compile error: String requires import "String"');
    }

    const output: Value[] = [];
    executeStatements(statements, new Map(), output);
    return output;
}

export function formatValue(value: Value): string {
    switch (value.kind) {
        case "int":
        case "double":
            return value.value.toString();
        case "bool":
            return value.value ? "True" : "False";
        case "string":
            return value.value;
        case "array":
            return `[${value.value.map(item => item.toString()).join(",")}]`;
        case "function":
            return runtimeError("cannot print a function");
    }
}

export function formatOutput(values: Value[]): string {
    return values.map(formatValue).join("\n") + (values.length === 0 ? "" : "\n");
}
