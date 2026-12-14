using System;
using System.Data;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Forms.Design;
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
        }

        // Update line numbers
        private void CodeEditor.TextChanged(
            object sender, TextChangedEventArgs e
        )
        {
            if (LineNumbers == null)
            {
                return;
            }

            int count = CodeEditor.Text.Count(c => c == '\n') + 1;
            LineNumbers.Text = string.Join(
                "\n",
                Enumerable.Range(1, count)
            );

            UpdateStatus();
        }

        // Update cursor position
        private void CodeEditorSelectionChanged(
            object sender, RoutedEventArgs e
        )
        {
            UpdateStatus();
        }

        private void UpdateStatus()
        {
            if (StatusText == null || CodeEditor == null)
            {
                return;
            }

            int index = CodeEditor.CaretIndex;
            int line = CodeEditor.GetLineIndexFormCharacterIndex(index);

            if (line < 0)
            {
                return;
            }

            int column = index - CodeEditor.GetLineIndexFormCharacterIndex(line);

            StatusText.Text = $"Ln {line + 1}, Col {column + 1}";
        }

        // Synchronize line number scrolling
        private void EditorScrollChanged(
            object sender, ScrollChangedEventArgs e
        )
        {
            LineNumberScroll?.ScrollToVerticalOffset(e.VerticalOffset);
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