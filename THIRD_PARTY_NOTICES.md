# 第三方组件与许可

[简体中文](#简体中文) · [English](#english)

## 简体中文

camelliaMd 的原创代码采用 MIT License（见根目录的 LICENSE）。第三方代码、字体、运行库与工具仍分别受其自身许可证约束。

| 组件 | 用途 | 许可与来源 |
| --- | --- | --- |
| MD4C 0.6.0 | Markdown 解析 | MIT（见 third_party/md4c/LICENSE.md 或发行包 licenses/MD4C.md），[上游仓库](https://github.com/mity/md4c) |
| MicroTeX | LaTeX 渲染 | MIT，[上游仓库](https://github.com/NanoMichael/MicroTeX)；字体许可另见其资源目录 |
| Tree-sitter | 代码语法高亮 | MIT（见 grammar/LICENSE.tree-sitter.txt 或发行包 licenses/Tree-sitter.txt），[上游仓库](https://github.com/tree-sitter/tree-sitter)；仓库中保留生成解析器所需的 Tree-sitter 头文件 |
| mermaid-rs-renderer 0.3.1 | Mermaid 图表渲染 | MIT，[crate](https://crates.io/crates/mermaid-rs-renderer)；其传递依赖的确切版本见 `bridge/Cargo.lock` |
| Qt 6.12.1 | 原生窗口、控件、文字及图形绘制、脚本辅助进程 | 当前动态链接模块和插件可使用 LGPL-3.0；[Qt 许可证](https://www.qt.io/development/open-source-lgpl-obligations) |
| Microsoft Visual C++ Redistributable | MSVC 运行库 | Microsoft 再发行许可 |

## 二进制发行

构建脚本将项目自身 MIT 许可证、第三方许可证和 Rust 依赖许可随程序分发，Qt 组件清单保存在 `licenses/Qt`。MicroTeX 字体许可随资源目录保留。

Qt 库及插件动态链接，可由用户替换为 ABI 兼容版本。允许为调试这些库的修改而进行必要的逆向工程。Qt 6.12.1 对应上游源码位于 [Qt 源码归档](https://download.qt.io/archive/qt/6.12/6.12.1/submodules/)。

公开分发二进制文件时，需继续满足所用 Qt 组件的 LGPL 或其他适用许可，包括提供实际分发版本的完整对应源码及修改、保留许可和版权声明。详见 [Qt 对 LGPL 的说明](https://www.qt.io/development/open-source-lgpl-obligations)。

---

## English

Original camelliaMd code is licensed under the MIT License (see `LICENSE` at the project root). Third-party code, fonts, runtimes and tools retain their own licenses.

| Component | Purpose | License and source |
| --- | --- | --- |
| MD4C 0.6.0 | Markdown parsing | MIT. See `third_party/md4c/LICENSE.md` or `licenses/MD4C.md` in the distribution. [Repository](https://github.com/mity/md4c) |
| MicroTeX | LaTeX rendering | MIT. See the resource directory for separate font licenses. [Repository](https://github.com/NanoMichael/MicroTeX) |
| Tree-sitter | Syntax highlighting | MIT. See `grammar/LICENSE.tree-sitter.txt` or `licenses/Tree-sitter.txt` in the distribution. The repository retains the headers needed by the generated parsers. [Repository](https://github.com/tree-sitter/tree-sitter) |
| mermaid-rs-renderer 0.3.1 | Mermaid diagram rendering | MIT. See `bridge/Cargo.lock` for exact transitive dependency versions. [Crate](https://crates.io/crates/mermaid-rs-renderer) |
| Qt 6.12.1 | Native windows, widgets, text, graphics and the script helper | The dynamically linked modules and plugins used here are available under LGPL-3.0. [Qt licensing](https://www.qt.io/development/open-source-lgpl-obligations) |
| Microsoft Visual C++ Redistributable | MSVC runtime | Microsoft redistribution terms |

### Binary distributions

The packaging scripts include the project’s MIT License, third-party notices and Rust dependency licenses. See `licenses/Qt` for Qt materials. MicroTeX font licenses remain with their resources.

Qt libraries and plugins are dynamically linked and may be replaced with ABI-compatible versions. Reverse engineering necessary to debug modifications to these libraries is permitted. See the [Qt 6.12.1 source archive](https://download.qt.io/archive/qt/6.12/6.12.1/submodules/).

Public binary distributions must comply with the LGPL or other applicable terms for the Qt components used. This includes providing the complete corresponding source for the versions distributed, including modifications, and retaining license and copyright notices. See [Qt’s LGPL guidance](https://www.qt.io/development/open-source-lgpl-obligations).
