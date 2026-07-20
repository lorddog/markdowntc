# MarkdownTC

A [Total Commander](https://www.ghisler.com/) WLX Lister plugin that renders Markdown files with syntax highlighting and a dark theme.

## Features

- Full Markdown rendering — headings, paragraphs, bold/italic, inline code, links, lists, blockquotes, horizontal rules, tables, fenced code blocks
- Syntax highlighting for C/C++, C#, Java, Kotlin, JavaScript, TypeScript, Python, Rust, Go, SQL, Bash, PowerShell and more
- [Catppuccin Mocha](https://github.com/catppuccin/catppuccin) dark color theme
- DPI-aware layout that adapts to your display scaling
- Re-renders automatically when the Lister window is resized
- Search the rendered text via TC's Lister search bar (Ctrl+F, F3, F7)
- Click links to other Markdown files to open them in the same Lister window; go back with ESC or the mouse "back" button (external links and `mailto:` open in the default browser/app)
- Right-click context menu to copy selected text
- ESC key closes the Lister as expected

## Requirements

- Windows 10 or later (64-bit or 32-bit)
- Total Commander 9.0 or later
- Visual Studio 2022 (MSVC) and CMake 3.25+ for building from source

## Installation

1. Download `markdowntc.wlx64` (64-bit) and/or `markdowntc.wlx` (32-bit) from the `dist/` folder.
2. In Total Commander open **Configuration → Options → Lister Plugins**.
3. Click **Add** and select the `.wlx64` / `.wlx` file.
4. Move it to the top of the list so it takes priority for `.md` and `.markdown` files.
5. Set the file extensions: `*.md,*.markdown`

## Building from Source

```bat
git clone https://github.com/LordDog/markdowntc.git
cd markdowntc
build.bat
```

Both architectures are built and placed in `dist/`:

| File | Architecture |
|------|-------------|
| `dist/markdowntc.wlx64` | 64-bit |
| `dist/markdowntc.wlx`   | 32-bit |

You can also pass a build configuration:

```bat
build.bat Debug
build.bat Release
```

Or use PowerShell:

```powershell
.\build.ps1 -Config Release
```

To build a single architecture manually:

```bat
cmake -B build64 -A x64
cmake --build build64 --config Release
```

## Dependencies

- [md4c](https://github.com/mity/md4c) — fast C Markdown parser, fetched automatically by CMake at build time

## License

Copyright (c) 2026 LordDog

Open source — feel free to use, modify, and distribute. Credits are appreciated but not required.
