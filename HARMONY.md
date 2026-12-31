# camelliaMd · HarmonyOS ARM64

[简体中文](#简体中文) · [English](#english)

## 简体中文

v0.3.18 实验版面向 HarmonyOS 6.0.2（API 22）及以上的 ARM64 鸿蒙电脑（2in1）、平板和手机，共用一个 HAP。三端复用桌面编辑器、MD4C、Tree-sitter 和四语界面资源。构建时，Python 在输出目录将 C++ 模块接口转换为头文件，适配 DevEco 的 Clang 15。Windows 和 Ubuntu 仍使用原来的模块构建。

### 编辑与存储

- **电脑** 根据设备类型（2in1 或 PC）启动桌面主窗口，保留设置、历史记录、大纲、查找、文件编码和导出。配置写入应用私有目录。Ctrl+O 进入文件页，Ctrl+S 保存，Ctrl+Shift+S 另存。
- **手机和平板** 默认逐段即时渲染。右上角显示当前模式（源码或预览），点击切换。移动端源码保留标题字号和颜色。文件菜单提供阅读模式、缩放、查找和教程。底栏「＋」可插入公式、Mermaid 流程图、表格、任务列表和图片，也可转换公式标记。底栏支持撤销、重做、标题、粗体、斜体、行内代码和大纲。窄屏可在编辑、大纲和预览间切换。宽度达到 760 个逻辑像素时，左侧显示大纲，进入阅读模式后编辑与预览并排。调整宽度时沿用同一个文档和撤销栈。
- **三端渲染** 使用 MicroTeX 显示行内和块级公式，使用桌面版 Rust 渲染器显示 Mermaid 的 graph 和 flowchart 流程图，支持明暗主题及 PNG、SVG 导出。渲染任务在应用内后台线程运行，不支持定义持久宏。第三方许可可在「设置 → 信息」查看。
- **电脑端脚本** 仅在点击「预览脚本」后处理 HTML 中的 JavaScript。独立沙箱子进程使用 QJSEngine 和有限的文档接口，输入和输出各限制 64 KiB，通信超时 2.5 秒。只运行可信脚本。系统无法启动子进程时，保留源码。
- **设置** 手机和平板可从顶栏打开常规、背景图片和组件样式。语言重启后生效。手机界面和正文、标题等组件均跟随设备字体，忽略旧版字体选择。平板和电脑保留字体选项。修改设置后自动保存，返回手势或左上角箭头返回编辑器。手机的汉字由鸿蒙全局字体集绘制。进入前台时重新检查主题字形，其他字符由 Qt 处理。此功能使用 Qt GuiPrivate，升级 Qt 需重新编译并验证。
- **移动端文件** 「文件」菜单可打开历史记录、按编码打开或另存，导出 HTML、PDF 和 DOCX。打开「大纲 → 文件」时，新文档和恢复的草稿显示「未保存」，默认浏览「应用内文档」。打开外部文件后，可在「当前文件夹」和「应用内文档」之间切换。向上浏览止于各自的起始目录。若只获得单个文件的权限，点击「系统文件」可重新选择。默认识别 UTF-8 和带 BOM 的 UTF-16，其他编码请手动选择，具体支持取决于设备的编码库。保存前检查外部修改。停笔约 750 毫秒、离开前台或关闭窗口时保存一份草稿。关闭窗口不会弹出保存提示或覆盖原文件。重启后以未命名文档恢复。应用内文档需在卸载前另存到外部。
- **限制** 系统选择器授权的目录若不允许创建临时文件，原子保存可能失败。移动端可选「保存到应用」。外部脚本执行暂缓适配。手机和平板不运行脚本，独立预览沿用编辑器的排版和公式、流程图渲染，不加载外部图片。移动界面不含桌面多窗口。

### 在 Windows 中构建

使用 Qt 6.12.1 的 `harmonyos_arm64_v8a` 和 `msvc2022_64` 套件、Qt Tools 中的 CMake 和 Ninja、DevEco Studio 自带的 SDK 及 Node、Hvigor、JBR，以及 Python 3.10+。另需 Rust、Cargo、MicroTeX 及 Qt QML 模块。新环境先运行 rustup target add aarch64-unknown-linux-ohos，并在仓库根目录执行 cargo fetch --locked --manifest-path bridge/Cargo.toml。MicroTeX 默认位置为 C:/code/thirdParty/MicroTeX-master，可修改 TEX。与桌面工程共用 Tree-sitter 源码，默认位置为 `C:/code/thirdParty/tree-sitter-master`，可在 CMake 缓存中修改 TS。主机测试还需要桌面版 MSVC 开发环境。在仓库根目录运行 PowerShell。

```powershell
.\tools\harmony.ps1 test
.\tools\harmony.ps1 package
```

`test` 在 Windows 离屏运行鸿蒙桌面、手机和平板界面的回归测试。`build` 只交叉编译，`project` 生成 DevEco 工程，`package` 完成前两步并构建、校验未签名 HAP。可传入 `-QtDir`、`-QtVersion`、`-DevEco` 修改路径。脚本使用 DevEco 已安装的 Hvigor 包，避免为构建另外安装 pnpm 或创建目录链接。

### 真机验证

1. 在 DevEco Studio 中打开 `out/harmony-arm64/harmonyos-build`，等待工程同步。不要打开顶层 CMake 仓库作为 ArkTS 工程。
2. 使用自己的开发者账号和已授权设备配置调试签名。默认应用标识为 `com.yukigamau.camelliamd`。如需更改，请先在 `harmony/mobile.cmake` 和 `tools/check_hap.py` 中同步调整。请勿提交签名材料。
3. 选择 ARM64 设备并运行 `entry`。验证中文输入、横竖屏切换、系统文件选择器、私有保存、退出恢复和预览。未签名 HAP 不能直接安装。
4. 修改 C++ 后运行 `.\tools\harmony.ps1 sync`，更新应用库和返回手势处理代码并保留签名配置，再在 DevEco 中运行。`project` 和 `package` 遇到已有签名配置时分别停止和改用独立的 harmonyos-unsigned 目录。

### 应用市场发行

中文名称为山茶花MD，英文名称为 camelliaMd。手机和平板从「设置 → 常规 → 隐私政策」查阅，电脑从设置的「关于」区域进入。中英文原文见 [隐私政策](harmony/privacy-zh.txt) 和 [Privacy policy](harmony/privacy-en.txt)。

在 DevEco 的 default 产品中配置发布签名后，执行 `.\tools\harmony.ps1 release`。该命令保留已有签名配置，同步应用库、图标名称和权限声明，调用 Hvigor 的 assembleApp。仅上传 `out/harmony-arm64/harmonyos-build/build/outputs/default/` 下本次构建的已签名 .app 文件。构建命令不会上传应用。请单独备份签名材料，清理 out 前先备份本地工程配置。

`package` 的未签名产物位于 `release/0.3.18/harmonyos/`。打包校验覆盖归档完整性、包名、版本、目标设备、ARM64 库、ArkTS 字节码及资源。尚未完成真机测试。

## English

This experimental build targets ARM64 PCs (2in1), tablets and phones running HarmonyOS 6.0.2 (API 22) or later. All three use the desktop editor, MD4C, Tree-sitter and the same four localizations. For DevEco Clang 15, Python generates conventional headers from the module interfaces in the build directory. Windows and Ubuntu keep their regular module builds.

### Editing and storage

- **PC** devices identified as 2in1 or PC open the desktop window with preferences, recent files, outline, search, encoding and export. Ctrl+O opens the files page, Ctrl+S saves and Ctrl+Shift+S saves a copy.
- **Phones and tablets** render Markdown in place. The top-right button shows the current mode. Tap it to switch between source and editable live preview. Mobile source mode keeps heading sizes and colors. The file menu includes reading mode, zoom, search and the tutorial. Use **+** to insert math, Mermaid flowcharts, tables, task lists and images or to convert math delimiters. The touch bar provides undo, redo, heading levels, bold, italic, inline code and outline navigation. At 760 logical pixels and above the outline docks beside the editor. Reading mode switches to a split view. Resizing keeps the document, cursor and undo history.
- **Rendering on all devices** uses MicroTeX for inline and display math and the desktop Rust engine for Mermaid graph and flowchart diagrams. Both support light and dark themes and PNG/SVG export. Rendering uses in-process worker threads. Persistent macro definitions are disabled. See Settings → Information for dependency notices.
- **Desktop script preview** runs only on explicit request. The isolated native child uses QJSEngine with a limited document API, a 64 KiB cap per direction and a 2.5-second communication timeout. Run only trusted scripts. There is no in-process fallback.
- **Settings** on the mobile toolbar provides general preferences, wallpaper and component styling. Language changes apply on restart. Phones inherit the device font for the interface and document, ignoring previous font choices. Tablets and PCs retain font controls. Changes save automatically. Swipe back or tap the back arrow to return to the editor. Phones use the HarmonyOS global font collection for Han glyphs, check for changes on foreground entry and retain Qt for other scripts. Rebuild and test the Qt GuiPrivate adapter when upgrading Qt.
- **Mobile storage** supports history, opening and saving with a specific encoding, browsing permitted folders and exporting HTML, PDF and DOCX. UTF-8 and BOM-marked UTF-16 are detected automatically. Other codecs depend on device support. Saving checks for external changes. The Files tab starts in My documents for new or recovered notes. For an external document, switch between My documents and Current folder. Each is a navigation root. Use System files to pick another document if access is limited to a single file. The app saves one recovery draft after 750 ms of inactivity, when leaving the foreground or on close. Closing does not prompt or overwrite the original file. Recovery opens an unsaved, untitled document. Export private notes before uninstalling.
- **Limitations** Some providers restrict adjacent temporary files, which can prevent atomic saves. On mobile, use **Save in app**. External script execution is on hold. Phones and tablets do not execute scripts. Mobile preview uses the same formatting, math and flowchart rendering as the editor and skips external images. The mobile UI omits desktop multi-window controls.

### Building and testing

Run the PowerShell commands above from the repository root. The default setup uses Qt 6.12.1 for HarmonyOS ARM64 and MSVC x64, Qt Tools CMake and Ninja, DevEco Studio with the bundled SDK, Node, Hvigor and JBR, and Python 3.10+. Install Qt QML, Rust and Cargo. Run rustup target add aarch64-unknown-linux-ohos and cargo fetch --locked --manifest-path bridge/Cargo.toml on a fresh setup. Set TEX if MicroTeX is outside C:/code/thirdParty/MicroTeX-master. Set the CMake cache variable TS if the Tree-sitter source is outside C:/code/thirdParty/tree-sitter-master. The host test also needs MSVC. Override paths with `-QtDir`, `-QtVersion` and `-DevEco`.

- `test` tests the HarmonyOS desktop, phone and tablet layouts on the Windows host with Qt’s offscreen platform.
- `build` cross-compiles the native library. `project` also generates a DevEco project. `package` additionally assembles and checks an unsigned HAP in `release/0.3.18/harmonyos/`.
- Open `out/harmony-arm64/harmonyos-build` in DevEco Studio. Configure development signing with your account and an authorized ARM64 device for `com.yukigamau.camelliamd`, then run `entry`. The unsigned HAP cannot be installed directly. Keep signing credentials out of Git.
- For a store build, configure the release certificate and profile for the default product in DevEco and run `.\tools\harmony.ps1 release`. The signed App Pack is generated under `out/harmony-arm64/harmonyos-build/build/outputs/default/`. No upload is performed. Keep signing material outside the build tree. See the [privacy policy](harmony/privacy-en.txt).
- To update a signed development project, run `.\tools\harmony.ps1 sync` to update the application libraries and Back gesture handlers before rebuilding in DevEco. With signing configured, project regeneration stops and package builds use a separate harmonyos-unsigned directory.

Archive checks cover integrity, identity, version, device types, ARM64 libraries, ArkTS bytecode and resources. Device testing is still required for text input, rotation, file access, recovery and preview.
