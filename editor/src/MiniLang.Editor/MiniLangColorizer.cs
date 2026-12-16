using System.Windows.Media;
using ICSharpCode.AvalonEdit.Document;
using ICSharpCode.AvalonEdit.Rendering;

namespace MiniLang.Editor;

internal sealed class MiniLangColorizer(MiniLangGrammar grammar) : DocumentColorizingTransformer
{
    protected override void ColorizeLine(DocumentLine line)
    {
        string text = CurrentContext.Document.GetText(line);
        foreach (MiniLangGrammar.Token token in grammar.Tokenize(text))
        {
            Brush? color = token.Scope switch
            {
                "keyword.c" => Brushes.CornflowerBlue,
                "control.c" => Brushes.MediumPurple,
                var scope when scope.StartsWith("comment.") => Brushes.DarkGray,
                var scope when scope.StartsWith("string.") => Brushes.Salmon,
                var scope when scope.StartsWith("keyword.declaration.") => Brushes.CornflowerBlue,
                var scope when scope.StartsWith("keyword.control.") => Brushes.MediumPurple,
                var scope when scope.StartsWith("constant.language.") => Brushes.CornflowerBlue,
                var scope when scope.StartsWith("constant.numeric.") => Brushes.LightGreen,
                var scope when scope.StartsWith("support.function.") => Brushes.LightGoldenrodYellow,
                var scope when scope.StartsWith("variable.language.register.") => Brushes.LightSkyBlue,
                var scope when scope.StartsWith("variable.other.definition.") => Brushes.LightSkyBlue,
                var scope when scope.StartsWith("variable.other.") => Brushes.LightSkyBlue,
                var scope when scope.StartsWith("keyword.operator.") => Brushes.LightGray,
                var scope when scope.StartsWith("punctuation.") => Brushes.Gold,
                _ => null
            };
            if (color is not null)
            {
                ChangeLinePart(line.Offset + token.Start, line.Offset + token.Start + token.Length,
                    element => element.TextRunProperties.SetForegroundBrush(color));
            }
        }
    }
}
