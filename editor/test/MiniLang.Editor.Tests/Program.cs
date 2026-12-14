using MiniLang.Editor;

MiniLangGrammar grammar = MiniLangGrammar.Load(Path.Combine(AppContext.BaseDirectory, "mini.tmLanguage.json"));

Check("let count = 12;", [
    ("let", "keyword.declaration.mini"),
    ("count", "variable.other.definition.mini"),
    ("=", "keyword.operator.mini"),
    ("12", "constant.numeric.integer.mini")
]);
Check("letter = true && false;", [
    ("letter", "variable.other.mini"),
    ("=", "keyword.operator.mini"),
    ("true", "constant.language.boolean.mini"),
    ("&&", "keyword.operator.mini"),
    ("false", "constant.language.boolean.mini")
]);
Check("let 変数 = 1; print(変数);", [
    ("let", "keyword.declaration.mini"),
    ("変数", "variable.other.definition.mini"),
    ("=", "keyword.operator.mini"),
    ("1", "constant.numeric.integer.mini"),
    ("print", "support.function.mini"),
    ("(", "punctuation.section.parens.mini"),
    ("変数", "variable.other.mini"),
    (")", "punctuation.section.parens.mini")
]);
Console.WriteLine("MiniLang grammar checks passed.");

void Check(string text, (string Text, string Scope)[] expected)
{
    var actual = grammar.Tokenize(text)
        .Select(token => (text.Substring(token.Start, token.Length), token.Scope))
        .ToArray();
    if (!actual.SequenceEqual(expected))
        throw new InvalidOperationException($"Unexpected tokens for: {text}");
}
