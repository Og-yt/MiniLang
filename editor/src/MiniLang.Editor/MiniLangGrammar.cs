using System.IO;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace MiniLang.Editor;

internal sealed class MiniLangGrammar
{
    private readonly List<Rule> rules;

    private MiniLangGrammar(List<Rule> rules) => this.rules = rules;

    public static MiniLangGrammar Load(string path)
    {
        using JsonDocument document = JsonDocument.Parse(File.ReadAllText(path));
        List<Rule> rules = [];
        foreach (JsonElement pattern in document.RootElement.GetProperty("patterns").EnumerateArray())
        {
            foreach (JsonProperty property in pattern.EnumerateObject())
            {
                if (property.Name is not ("match" or "name" or "captures"))
                    throw new FormatException($"Unsupported grammar property: {property.Name}");
            }

            if (!pattern.TryGetProperty("match", out JsonElement match))
                throw new FormatException("Only match rules are supported in the MiniLang grammar.");

            string expression = match.GetString() ?? throw new FormatException("Missing match expression.");
            string? scope = pattern.TryGetProperty("name", out JsonElement name) ? name.GetString() : null;
            Dictionary<int, string> captures = [];
            if (pattern.TryGetProperty("captures", out JsonElement captureElement))
            {
                foreach (JsonProperty capture in captureElement.EnumerateObject())
                {
                    if (!int.TryParse(capture.Name, out int index))
                        throw new FormatException($"Invalid capture index: {capture.Name}");
                    captures.Add(index, capture.Value.GetProperty("name").GetString()
                        ?? throw new FormatException("Missing capture scope."));
                }
            }

            if (scope is null && captures.Count == 0)
                throw new FormatException("A grammar rule must have a name or captures.");

            rules.Add(new Rule(new Regex(expression, RegexOptions.CultureInvariant,
                TimeSpan.FromSeconds(1)), scope, captures));
        }

        return new MiniLangGrammar(rules);
    }

    public IEnumerable<Token> Tokenize(string line)
    {
        int position = 0;
        while (position < line.Length)
        {
            Rule? selectedRule = null;
            Match? selectedMatch = null;
            foreach (Rule rule in rules)
            {
                Match match = rule.Expression.Match(line, position);
                if (match.Success && (selectedMatch is null || match.Index < selectedMatch.Index))
                {
                    selectedRule = rule;
                    selectedMatch = match;
                }
            }

            if (selectedRule is null || selectedMatch is null)
                yield break;
            if (selectedMatch.Length == 0)
                throw new FormatException("MiniLang grammar rules must not match empty text.");

            if (selectedRule.Scope is not null)
                yield return new Token(selectedMatch.Index, selectedMatch.Length, selectedRule.Scope);
            foreach ((int index, string scope) in selectedRule.Captures)
            {
                if (index >= selectedMatch.Groups.Count)
                    throw new FormatException($"Capture group {index} does not exist.");
                Group group = selectedMatch.Groups[index];
                if (group.Success && group.Length > 0)
                    yield return new Token(group.Index, group.Length, scope);
            }

            position = selectedMatch.Index + selectedMatch.Length;
        }
    }

    private sealed record Rule(Regex Expression, string? Scope, Dictionary<int, string> Captures);
    internal sealed record Token(int Start, int Length, string Scope);
}
