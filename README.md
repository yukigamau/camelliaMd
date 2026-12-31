# camelliaMd

**简体中文** · [English](README.en.md)

<img src="resource/camellia.png" alt="camelliaMd" width="144">

一款轻量级、离线 Markdown 编辑器，使用 C++23、Qt Widgets 和原生实时渲染。

> **关于项目的诞生**  
> 本项目的主要程序代码、界面实现、构建脚本和测试均由 **ChatGPT（OpenAI）** 完成。项目发起者 [yukigamau](https://github.com/yukigamau) 提出需求、设计方向及使用反馈，并负责项目维护。camelliaMd 是一次人与 AI 共同开发完整桌面软件的实践。

- 开发版本 **0.3.18**
- 平台 Windows x64，Ubuntu 24.04 x64 与 [HarmonyOS ARM64](HARMONY.md) 为实验性支持
- 项目许可证 [MIT](LICENSE)

## 下载

[下载 v0.2.10](https://github.com/yukigamau/camelliaMd/releases/tag/v0.2.10) · [双语发布说明](RELEASE.md) · [Windows 使用指南](PORTABLE.md) · [Ubuntu 指南](UBUNTU.md)

Windows x64 用户可选安装版（`-setup.exe`）或便携版（`.zip`）。Ubuntu 24.04 x64 用户请选择实验版（`.tar.gz`）。便携版请完整解压到可写目录，升级前备份 `data`。

## v0.3.18 开发版

将本地 Markdown 或文本文件拖到开始页或编辑区即可打开。已有文档会保留在原窗口，同时拖入多个文档时分别打开。单独拖入图片仍会在编辑区插入图片。

## v0.2 系列亮点

v0.2.10 是 v0.1.23 之后的首个公开版本。现在可以在多个窗口同步编辑同一文档，用多光标批量修改文本，折叠标题，直接运行代码块，并导出 HTML、PDF 和 DOCX。界面支持简体中文、繁體中文、英语和日语，另提供 Ubuntu 24.04 x64 实验版。

## 功能

- **同区实时渲染**。正文、标题、列表、引用、链接、表格及图片在同一编辑区展示，保留 Markdown 原文与编辑能力。
- **公式和图表**。支持 LaTeX 行内及独立公式、Mermaid 流程图，按需使用本地渲染进程。
- **代码编辑**。C++、C#、Python、JavaScript、Mermaid 语法高亮，行内代码与代码块边框、复制按钮、Tab 输入及转换。
- **多窗口编辑**。同一文档可在多个窗口同步编辑，新建文档不影响原有窗口；底栏提供实时字数统计。
- **文档导航**。大纲、文件侧栏、搜索、最近文件与收藏，支持相对路径和 LaTeX 补全。
- **图片处理**。支持本地文件和剪贴板图片粘贴、相对及绝对路径、按需保存网络图片，以及图片和公式 PNG/SVG 导出。
- **个性化外观**。深浅主题、系统跟随、玫红强调色、字体、组件样式、背景图片与亚克力效果。
- **文档导出**。在「设置 → 导出」生成 HTML、PDF 或 DOCX，可选择打包本地资源、添加 PDF 目录或保留 DOCX 样式。
- **文件管理**。自动保存、撤销重做、编码转换、只读保护、文件移动与本地资源复制。
- **Windows 集成**。安装向导、卸载程序、Markdown 文件图标及“打开方式”注册。

编辑器不需要浏览器内核，预览远程图片或视频封面时会向图片地址发起网络请求。HTML 支持常用语义标签和字符实体，脚本预览为手动触发的独立辅助进程，仅应对可信文档启用。

## 快速开始

从源码生成便携包或安装包的方法见下文。发行文件与构建产物不提交至 Git 仓库。

- 安装版默认安装在 `C:\Program Files\camelliaMd`，个人数据位于 `%LOCALAPPDATA%\camelliaMd\data`。
- 便携版将设置和历史记录保存在程序目录旁的 `data`。
- [《山茶花观察簿》示例文档](examples/sample.md) 展示了编辑器支持的主要语法。

| 快捷键 | 操作 |
| --- | --- |
| Ctrl+1～6 | 设置标题级别（主键盘） |
| Ctrl+F | 查找 |
| Ctrl+/ | 切换源码模式 |
| Ctrl+\ | 显示或隐藏视图侧栏 |
| Ctrl+Shift+8 | 切换换行标记 |
| Ctrl+滚轮 | 缩放 |
| Ctrl+0 | 恢复 100% 缩放 |
| Alt + 单击 | 添加或移除源码光标 |
| Alt + 拖动 | 按显示位置框选或添加多行光标 |
| Esc | 退出多光标编辑 |
| Alt+= | 插入公式 |
| Ctrl+S | 保存 |

详细操作、格式支持范围及数据存储说明见 [使用指南](PORTABLE.md)。开发记录和验证边界见 [PROGRESS.md](PROGRESS.md)。

## Ubuntu 24.04 x64

构建、测试和发布命令见 [Ubuntu 指南](UBUNTU.md)。开始页的「教程」使用 [Markdown 教程](prompt/markdown_tutorial.md)，打开后可另存为新文档。

## Windows 从源码构建

在项目根目录启动 PowerShell，选择一个尚不存在的构建目录。工具不会覆盖现有目录或同名发布包。请先阅读下方「本机依赖」。

```powershell
.\tools\release.cmd v0.3.18
```

依次调用 CMake、Ninja、Cargo、CTest、tools/package.py 和 tools/verify.py。成功后，ZIP 保存在 release/0.3.18/，metrics.json、portable-ui.png 和 Testing/Temporary/LastTest.log 在 out/ 下的对应构建目录中。验证会创建一个含中文及空格的解压目录，启动并关闭开始页及示例，再用单独的副本执行界面测试。请在可交互的 Windows 会话运行。

### Windows 目标架构

默认使用 x64。构建 x86 或 arm64 时，先设置环境变量 CAM_ARCH 为 x86 或 arm64，QT_ROOT 指向对应的 Windows MSVC Qt 目录（含 QtCore 私有头文件）。Rust 需要对应的 i686-pc-windows-msvc 或 aarch64-pc-windows-msvc 标准库，Visual Studio 需要对应的编译器和运行库。每个架构使用独立构建目录，在可执行目标程序的 Windows 环境运行测试。运行 python tools/installer.py 时保持相同的 CAM_ARCH。打包时会验证 EXE 和 DLL 的机器类型。

### 本机依赖

- Qt 6.12.1 MSVC x64 套件（Core、Gui、Widgets、Svg、Qml、Test）。脚本要求 CMake 3.28 及以上版本，默认使用 C:/Qt/6.12.1/msvc2022_64 和 VS 18 自带的 CMake、Ninja。可通过 QT_ROOT 指定其他套件。打包复用现有 GCC 许可目录中的 GPL 和 LGPL 文本。
- C:/code/thirdParty/MicroTeX-master 与 C:/code/thirdParty/tree-sitter-master。CMake 可传 -DTEX=... 和 -DTS=...。不修改外部源码树。MicroTeX 按上游 C++17 兼容模式编译，应用为 C++23。src/xml/tinyxml2.h 用 Qt Core 实现该库资源读取所需的接口子集，不是通用 TinyXML2 实现。
- Rust stable x86_64-pc-windows-msvc，VS 18 Community 的 x64 C++ 工具链和可再发行库，Python 3.12。bridge/Cargo.lock 锁定 mermaid-rs-renderer 0.3.1。另一台开发机若没有对应缓存，先执行 cargo fetch --locked --target x86_64-pc-windows-msvc --manifest-path bridge/Cargo.toml，再离线构建。MD4C 0.6.0 内置于 third_party。
- Tree-sitter 运行库从外部源码直接编译。grammar/ 内含项目编写的三种轻量词法语法和已生成的 C 解析器。正常编译不需要 Node 或 tree-sitter.exe。

### 日常迭代

```powershell
.\tools\qt.cmd cmake -S . -B out/local -G Ninja -DCMAKE_BUILD_TYPE=Release
.\tools\qt.cmd cmake --build out/local --parallel 8
.\tools\qt.cmd ctest --test-dir out/local --output-on-failure
.\tools\qt.cmd out/local\camelliaMd.exe examples\sample.md
```

editor.typography 测试对比同一位置在源码和格式化状态下的普通文字像素轮廓。标题及格式化文字直接绘制到视口，公式和图表仍为图像。只测试文档核心可运行 tools/core.cmd。若调整 grammar/grammar.js，在 grammar 目录中按 cpp、python、javascript 分别设置环境变量 CAM_LANG，并执行 tree-sitter generate --abi 14 -o 对应语言名。首次生成使用 CLI 0.27.3。

## 生成安装包

运行前面的 release.cmd 完成同版本便携包验证，再从项目根目录运行 `python tools/installer.py`。需要 Inno Setup 7 和简体中文语言包，可用环境变量 `ISCC` 指定 ISCC.exe。安装包输出到 release，已有同版本安装包时不会覆盖。

安装脚本使用固定 AppId 支持后续升级。安装目录的 installed.ini 标记用于选择每用户数据目录。扩展名列表来自 src/app_resources.ixx，文件图标取自主程序资源 ID 2。卸载仅清理本应用的注册项和安装文件，保留个人数据。便携版迁移到安装版时，可在关闭编辑器后将原 data 复制到空的 `%LOCALAPPDATA%\camelliaMd` 目录。

## 源码入口

- cam.document 和 cam.markdown 使用 C++23 命名模块，接口位于 src/document.ixx 和 src/markdown.ixx，Qt 界面为 cam.ui 模块，src/ui.ixx 导出 25 个接口分区。应用代码统一用 .ixx 组织模块接口，按需使用 .cpp 实现单元。第三方库及兼容头保持上游要求的形式。src/window.cpp 处理文件、新建、另存和关闭确认。src/document.cpp 负责多编码解码与转换、未修改的字节保留和同目录临时文件替换。
- src/editor.cpp 以 QPlainTextEdit 保存可编辑源码，绘制非活动段落。src/markdown.cpp 将 MD4C 的回调转为事件。src/highlight.ixx 通过 Tree-sitter 对代码行着色，维护 C++ 多行注释状态。src/scrollbar.ixx 使用原生 QScrollBar 的交互和自定义绘制。复制测试使用 offscreen 隔离剪贴板，另有 Windows 原生窗口测量制表位、检查按钮、滚动条与高亮。
- src/render.cpp 是独立的离线绘制进程。公式与图表任务走标准输入和 PNG 标准输出。错误或 5 秒超时保留源码。Rust DLL 经 C ABI 返回 SVG，由 DLL 自己释放字符串。进程隔离用于故障恢复，不是权限沙箱。
- tests/ 包括文件、Markdown、SVG、图像和编辑器集成测试。

## 许可证与致谢

原创项目使用 [MIT License](LICENSE)。感谢 MD4C、MicroTeX、Tree-sitter、mermaid-rs-renderer、Qt 及其依赖项目的开发者。

第三方组件分别遵循自己的许可证，见 [第三方许可说明](THIRD_PARTY_NOTICES.md)。欢迎通过 GitHub Issues 提出使用反馈与建议。
