# camelliaMd

[简体中文](README.md) · **English**

<img src="resource/camellia.png" alt="camelliaMd" width="144">

A lightweight, offline Markdown editor built with C++23 and Qt Widgets. Edit the source under your cursor and see the rest of the document rendered in the same pane.

> **How the project started**  
> ChatGPT (OpenAI) wrote most of the application code, UI, build scripts and tests. [yukigamau](https://github.com/yukigamau) initiated the project, defined its requirements and design direction, provided feedback and maintains the repository.

**v0.3.18 (development)** · Windows x64 · Ubuntu 24.04 x64 (experimental) · [HarmonyOS ARM64](HARMONY.md#english) (experimental) · [MIT](LICENSE)

## Downloads

[Download v0.2.10](https://github.com/yukigamau/camelliaMd/releases/tag/v0.2.10) · [Release notes](RELEASE.md#english) · [Windows guide](PORTABLE.md#english) · [Ubuntu guide](UBUNTU.md#english)

On Windows x64, choose the installer (`-setup.exe`) or portable build (`.zip`). On Ubuntu 24.04 x64, choose the experimental `.tar.gz`. Extract portable builds into a writable directory. Back up `data` before upgrading.

## v0.3.18 development build

Drop local Markdown or text files onto Home or the editor to open them. Existing documents stay open, and each additional file opens in a separate window. Dropping an image alone into the editor still inserts it.

## What’s new in v0.2

v0.2.10 is the first public release since v0.1.23. Edit the same document across multiple windows, make changes with multiple cursors, fold sections, run code blocks and export to HTML, PDF or DOCX. The interface supports English, Japanese, Simplified Chinese and Traditional Chinese. An experimental Ubuntu 24.04 x64 build is also available.

## Features

- **Live editing.** Edit headings, lists, quotes, links, tables and images in place while keeping the Markdown source accessible.
- **Math and diagrams.** A local helper renders inline and display LaTeX and Mermaid flowcharts on demand.
- **Code.** Highlight C++, C#, Python, JavaScript and Mermaid, copy fenced code, and switch between tabs and spaces.
- **Multiple windows.** Edit the same document from independent views with synchronized content and a live character count.
- **Navigation.** Browse the outline, files, recent documents and favorites. Search visible text or source, and complete relative paths and LaTeX commands.
- **Images.** Paste files or clipboard images, use local paths or remote URLs, and export images, equations and diagrams as PNG or SVG.
- **Appearance.** Follow the system theme or choose light or dark mode. Customize fonts, accent colors, component styles, backgrounds and blur.
- **Export.** Create HTML with local assets, PDF with an optional table of contents, or DOCX with or without text styles.
- **Files.** Autosave, undo and redo, convert encodings, protect files and move documents with local resources.
- **Windows integration.** The installer provides Markdown file icons, Open with registration and an uninstaller.

The editor uses no browser engine. Previewing remote images or posters requests their URLs. It recognizes common HTML elements and entities. Only preview scripts from trusted documents. The separate helper process does not provide a security sandbox.

## Quick start

The Windows installer defaults to `C:\Program Files\camelliaMd` and stores personal data under `%LOCALAPPDATA%\camelliaMd\data`. Portable builds store settings and history in `data` beside the executable. Open the [sample document](examples/sample.md) or the [Chinese Markdown tutorial](prompt/markdown_tutorial.md) from Home.

| Shortcut | Action |
| --- | --- |
| Ctrl+1 through Ctrl+6 | Set heading level using the number row |
| Ctrl+F | Find |
| Ctrl+/ | Toggle source mode |
| `Ctrl+\` | Toggle the sidebar |
| Ctrl+Shift+8 | Toggle break marks |
| Ctrl+mouse wheel | Zoom |
| Ctrl+0 | Reset zoom to 100% |
| Alt+click | Add or remove a source cursor |
| Alt+drag | Select a rectangle or place cursors across lines |
| Esc | Exit multicursor editing |
| Alt+= | Insert math |
| Ctrl+S | Save |

See the [Windows guide](PORTABLE.md#english) for editing and storage details, the [Ubuntu guide](UBUNTU.md#english) for Linux builds, and the [development log](PROGRESS.md) for earlier test coverage and limitations (Chinese).

## Build on Windows

### Prerequisites

- Qt 6.12.1 MSVC x64 with Core, Gui, Widgets, Svg, Qml, Test and private QtCore headers. The scripts default to `C:/Qt/6.12.1/msvc2022_64` and Visual Studio 18 Community’s CMake (3.28+) and Ninja. Override the kit with `QT_ROOT`. Packaging also reads the GPL and LGPL texts from the local MinGW installation.
- MicroTeX and Tree-sitter sources in `C:/code/thirdParty/MicroTeX-master` and `C:/code/thirdParty/tree-sitter-master`. Override with `-DTEX=...` and `-DTS=...` when configuring CMake. MicroTeX builds as C++17 and the app as C++23. `src/xml/tinyxml2.h` implements only the resource-reading subset needed by MicroTeX, using Qt Core.
- Visual Studio 18 Community with the x64 C++ toolchain and redistributables, Python 3.12 and stable Rust for `x86_64-pc-windows-msvc`. `bridge/Cargo.lock` pins mermaid-rs-renderer 0.3.1. Before an offline build on a new machine, run `cargo fetch --locked --target x86_64-pc-windows-msvc --manifest-path bridge/Cargo.toml`.
- MD4C 0.6.0 is bundled under `third_party`. The Tree-sitter runtime builds from the external source tree. The project includes three lightweight grammars and generated C parsers under `grammar/`, so ordinary builds require neither Node.js nor the Tree-sitter CLI.

### Development loop

Run in PowerShell from the repository root.

```powershell
.\tools\qt.cmd cmake -S . -B out/local -G Ninja -DCMAKE_BUILD_TYPE=Release
.\tools\qt.cmd cmake --build out/local --parallel 8
.\tools\qt.cmd ctest --test-dir out/local --output-on-failure
.\tools\qt.cmd out/local\camelliaMd.exe examples\sample.md
```

Use `tools/core.cmd` for document-only tests. `editor.typography` compares text pixels in source and formatted views. Text is painted directly to the viewport, while math and diagrams are images. To regenerate the parsers after changing `grammar/grammar.js`, work in `grammar/`, set `CAM_LANG` to each of `cpp`, `python` and `javascript`, and run `tree-sitter generate --abi 14 -o <language>` for each. The original CLI was 0.27.3.

### Portable release and installer

Use an interactive Windows session and a fresh build directory. The scripts refuse to overwrite an existing build directory or release archive.

```powershell
.\tools\release.cmd v0.3.18
python tools/installer.py
```

The first command runs CMake, Ninja, Cargo, CTest, packaging and verification. It extracts the ZIP into a path containing spaces and Chinese characters, launches Home and the sample, then runs UI tests against a separate copy. Find the ZIP in `release/0.3.18/` and `metrics.json`, `portable-ui.png` and `Testing/Temporary/LastTest.log` under `out/v0.3.18/`.

The second command builds an installer from the verified ZIP. Install Inno Setup 7 with its language files, including Simplified Chinese. Set `ISCC` to the compiler path if necessary. The installer uses a stable AppId for upgrades, `installed.ini` for per-user storage, the extensions in `src/app_resources.ixx` and icon resource 2. Uninstalling retains personal data. To migrate, close the editor and copy the portable `data` folder into an empty `%LOCALAPPDATA%\camelliaMd` directory.

For x86 or ARM64, keep `CAM_ARCH` set to `x86` or `arm64` through installation packaging. Set `QT_ROOT` to the matching MSVC kit and install matching Visual Studio tools, redistributables and Rust target (`i686-pc-windows-msvc` or `aarch64-pc-windows-msvc`). Use separate build directories and test on Windows capable of running the target binaries. Packaging checks EXE and DLL architectures.

## Source map

- `src/document.ixx` and `src/markdown.ixx` expose the C++23 modules `cam.document` and `cam.markdown`. `src/ui.ixx` exports the `cam.ui` partitions. `src/window.cpp` handles document actions and close prompts. `src/document.cpp` handles encodings, unchanged bytes and same-directory file replacement.
- `src/editor.cpp` stores editable text in QPlainTextEdit and paints inactive paragraphs. `src/markdown.cpp` converts MD4C callbacks to events. `src/highlight.ixx` handles Tree-sitter highlighting and multiline C++ comments. `src/scrollbar.ixx` combines native interaction with custom painting.
- `src/render.cpp` reads requests from standard input and writes PNG to standard output. Errors or a five-second timeout leave the source visible. The Rust library returns SVG via a C ABI and frees its own strings.
- `tests/` covers files, Markdown, SVG, images and editor integration. Offscreen tests isolate clipboard operations. Native Windows tests also cover tab stops, controls, scrolling and highlighting.

## License and acknowledgments

Original code is under the [MIT License](LICENSE). Thanks to the developers of MD4C, MicroTeX, Tree-sitter, mermaid-rs-renderer, Qt and their dependencies. See [third-party notices](THIRD_PARTY_NOTICES.md#english) for separate licenses. Feedback is welcome on [GitHub Issues](https://github.com/yukigamau/camelliaMd/issues).
