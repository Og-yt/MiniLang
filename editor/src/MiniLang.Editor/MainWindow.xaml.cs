using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Text.Json;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using Microsoft.Win32;

namespace MiniLang.Editor
{
    public partial class MainWindow : Window
    {
        private string? currentFile;

        public MainWindow()
        {
            InitializeComponent();
            CodeEditor.TextArea.Caret.PositionChanged += CodeEditorCaretPositionChanged;

            ApplyHighlighting(null);
        }

        private static readonly Dictionary<string, string> LanguageByExtension = new(StringComparer.OrdinalIgnoreCase)
        {
            [".c"] = "C",
            [".h"] = "C",
            [".cpp"] = "C++",
            [".hpp"] = "C++",
            [".mini"] = "MiniLang",
            [".hs"] = "Haskell",
            [".lhs"] = "Haskell"
        };

        private static readonly Dictionary<string, string> GrammarByLanguage = new(StringComparer.Ordinal)
        {
            ["MiniLang"] = "mini.tmLanguage.json",
            ["Haskell"] = "haskell.tmLanguage.json",
            ["C"] = "c.tmLanguage.json",
            ["C++"] = "c.tmLanguage.json",
            ["ARM64"] = "arm64.tmLanguage.json",
            ["x86-64"] = "x86-64.tmLanguage.json"
        };

        private MiniLangColorizer? colorizer;
        private string? loadedGrammar;

        // Select the language from the file extension; unknown or missing extensions use MiniLang.
        private void ApplyHighlighting(string? path)
        {
            string extension = path is null ? "" : Path.GetExtension(path);
            string language = LanguageByExtension.GetValueOrDefault(extension, "MiniLang");
            ComboBoxItem? languageItem = LanguageSelector.Items
                .OfType<ComboBoxItem>()
                .FirstOrDefault(item => string.Equals(item.Content?.ToString(), language, StringComparison.Ordinal));
            if (languageItem is not null)
            {
                LanguageSelector.SelectedItem = languageItem;
            }

            ApplyHighlightingForLanguage(language);
        }

        private void ApplyHighlightingForLanguage(string language)
        {
            if (!GrammarByLanguage.TryGetValue(language, out string? grammarFile))
            {
                return;
            }

            if (grammarFile == loadedGrammar)
            {
                return;
            }

            try
            {
                MiniLangColorizer next = new(MiniLangGrammar.Load(Path.Combine(AppContext.BaseDirectory, grammarFile)));
                if (colorizer is not null)
                {
                    CodeEditor.TextArea.TextView.LineTransformers.Remove(colorizer);
                }

                CodeEditor.TextArea.TextView.LineTransformers.Add(next);
                colorizer = next;
                loadedGrammar = grammarFile;
                CodeEditor.TextArea.TextView.Redraw();
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException
                or JsonException or ArgumentException or FormatException
                or InvalidOperationException or KeyNotFoundException)
            {
                MessageBox.Show($"Could not load highlighting: {ex.Message}",
                    "MiniLang.Editor", MessageBoxButton.OK, MessageBoxImage.Error);
            }
        }

        // Open a file
        private void OpenFileClick(
            object sender, RoutedEventArgs e
        )
        {
            OpenFileDialog dialog = new()
            {
                Filter = "All Files (*.*)|*.*"
            };

            if (dialog.ShowDialog() == true)
            {
                LoadFile(dialog.FileName);
            }
        }

        // Load source code
        private void LoadFile(string path)
        {
            try
            {
                CodeEditor.Text = File.ReadAllText(path);
                currentFile = path;
                ApplyHighlighting(path);

                FileTab.Text = Path.GetFileName(path);
                Title = $"{FileTab.Text} - MiniLang.Editor";
            }
            catch (Exception ex)
            {
                MessageBox.Show(ex.Message);
            }
        }

        // Open a folder
        private void OpenFolderClick(
            object sender, RoutedEventArgs e
        )
        {
            OpenFolderDialog dialog = new();

            if (dialog.ShowDialog() == true)
            {
                FileTree.Items.Clear();

                DirectoryInfo directory = new(dialog.FolderName);

                TreeViewItem root = CreateDirectoryNode(directory);

                root.IsExpanded = true;

                FileTree.Items.Add(root);
            }
        }

        // Generate directory tree recursively
        private TreeViewItem CreateDirectoryNode(
            DirectoryInfo directory
        )
        {
            TreeViewItem node = new()
            {
                Header = directory.Name,
                Tag = directory.FullName
            };

            try
            {
                foreach (var dir in directory.GetDirectories())
                {
                    // Skip build and Git directorys
                    if (dir.Name is ".git" or "bin" or "obj")
                    {
                        continue;
                    }

                    // Avoid recursize symbolic links
                    if (dir.Attributes.HasFlag(
                        FileAttributes.ReparsePoint
                    ))
                    {
                        continue;
                    }

                    node.Items.Add(CreateDirectoryNode(dir));
                }

                foreach (var file in directory.GetFiles())
                {
                    node.Items.Add(new TreeViewItem
                    {
                        Header = file.Name,
                        Tag = file.FullName
                    });
                }
            }
            catch (UnauthorizedAccessException)
            {
                // Ignore inaccessible directories
            }
            catch (IOException)
            {
                // Ignore unavailable directories
            }

            return node;
        }

        // Open selected file
        private void FileTreeDoubleClick(
            object sender, MouseButtonEventArgs e
        )
        {
            if (FileTree.SelectedItem is TreeViewItem item
                && item.Tag is string path
                && File.Exists(path))
            {
                LoadFile(path);
            }
        }

        // Save source code
        private void SaveFile()
        {
            if (currentFile == null)
            {
                SaveFileDialog dialog = new()
                {
                    Filter = "All Files (*.*)|*.*"
                };

                if (dialog.ShowDialog() != true)
                {
                    return;
                }

                currentFile = dialog.FileName;
            }

            try
            {
                File.WriteAllText(
                    currentFile,
                    CodeEditor.Text
                );

                FileTab.Text = Path.GetFileName(currentFile);

                Title = $"{FileTab.Text} - MiniLang.Editor";
            }
            catch (Exception ex)
            {
                MessageBox.Show(ex.Message);
            }
        }

        private void SaveFileClick(
            object sender, RoutedEventArgs e
        )
        {
            SaveFile();
        }

        // Keyborad shortcuts
        private void WindowKeyDown(
            object sender, KeyEventArgs e
        )
        {
            if (Keyboard.Modifiers == ModifierKeys.Control && e.Key == Key.S)
            {
                SaveFile();
                e.Handled = true;
            }
            else if (e.Key == Key.F5)
            {
                RunMiniLangClick(this, new RoutedEventArgs());
                e.Handled = true;
            }
        }

        // Apply highlighting based on selected language
        private void LanguageSelector_SelectionChanged(
            object sender, SelectionChangedEventArgs e
        )
        {
            if (LanguageSelector.SelectedItem is ComboBoxItem selectedItem
                && selectedItem.Content?.ToString() is string language
                && CodeEditor is not null)
            {
                ApplyHighlightingForLanguage(language);
            }
        }

        private async void RunMiniLangClick(
            object sender, RoutedEventArgs e
        )
        {
            if (!RunButton.IsEnabled)
            {
                return;
            }

            RunButton.IsEnabled = false;
            OutputText.Clear();
            OutputText.Text = "Running MiniLang...";

            try
            {
                string projectRoot = FindProjectRoot();
                ProcessStartInfo startInfo = new()
                {
                    FileName = "cabal",
                    WorkingDirectory = projectRoot,
                    UseShellExecute = false,
                    CreateNoWindow = true,
                    RedirectStandardInput = true,
                    RedirectStandardOutput = true,
                    RedirectStandardError = true
                };
                startInfo.ArgumentList.Add("run");
                startInfo.ArgumentList.Add("minilang");

                using Process process = new()
                {
                    StartInfo = startInfo
                };

                if (!process.Start())
                {
                    throw new InvalidOperationException("Could not start the MiniLang process.");
                }

                Task<string> standardOutputTask = process.StandardOutput.ReadToEndAsync();
                Task<string> standardErrorTask = process.StandardError.ReadToEndAsync();

                await process.StandardInput.WriteAsync(CodeEditor.Text);
                process.StandardInput.Close();
                await process.WaitForExitAsync();

                string standardOutput = await standardOutputTask;
                string standardError = await standardErrorTask;
                OutputText.Text = standardOutput + standardError;

                if (process.ExitCode != 0)
                {
                    OutputText.Text +=
                        $"{Environment.NewLine}MiniLang exited with code {process.ExitCode}.";
                }
            }
            catch (Win32Exception ex)
            {
                OutputText.Text = $"Could not start Cabal. Make sure Cabal is installed and available on PATH.{Environment.NewLine}{ex.Message}";
            }
            catch (IOException ex)
            {
                OutputText.Text = ex.Message;
            }
            catch (InvalidOperationException ex)
            {
                OutputText.Text = ex.Message;
            }
            finally
            {
                RunButton.IsEnabled = true;
            }
        }

        private static string FindProjectRoot()
        {
            string[] startDirectories =
            [
                AppContext.BaseDirectory,
                Environment.CurrentDirectory
            ];

            foreach (string startDirectory in startDirectories)
            {
                DirectoryInfo? directory = new(startDirectory);

                while (directory is not null)
                {
                    if (File.Exists(Path.Combine(directory.FullName, "minilang.cabal")))
                    {
                        return directory.FullName;
                    }

                    directory = directory.Parent;
                }
            }

            throw new DirectoryNotFoundException(
                "Could not find minilang.cabal. Run the editor from within the MiniLang repository.");
        }

        private void CodeEditorCaretPositionChanged(object? sender, EventArgs e)
        {
            UpdateStatus();
        }

        private void UpdateStatus()
        {
            if (StatusText == null || CodeEditor == null)
            {
                return;
            }

            StatusText.Text = $"Ln {CodeEditor.TextArea.Caret.Line}, Col {CodeEditor.TextArea.Caret.Column}";
        }

        // Show or hide explorer
        private void ToggleExplorerClick(
            object sender, RoutedEventArgs e
        )
        {
            Grid grid = (Grid)ExplorerPanel.Parent;

            var column = grid.ColumnDefinitions[1];

            column.Width = column.Width.Value == 0 ? new GridLength(220) : new GridLength(0);
        }
    }
}