# camelliaMd · Windows x64

## 2026-12-24 · v0.2.4 链接、网络图片、折叠与排版

- 链接文字按 %XX 还原显示（链接目标保持原样）；http(s) 图片（含尖括号写法）只按 QImageReader 解码为位图，限制 24MB / 1.2e7 像素 / 15s 超时 / 4 次重定向，非 http(s) 拒收，不执行脚本。另存为等文件选择改用系统文件管理器。
- 「组件样式 → 段落」的「行间距(通用)」改为与其它设置同一列，并新增「首行缩进（通用）两个字符」开关（存 view/firstIndent），不用于引用、代码块和行间公式；打开后纯文本段落也通过渲染管线以支持缩进。
- 行间距默认 1.25，源码/当前段落编辑态按行缩放 QPlainTextDocumentLayout 的行位置生效（原生布局忽略 block lineHeight）；首行行内代码的上边框不再被块顶裁掉。
- 标题前新增展开/收缩三角，折叠会隐藏该标题到下一个同级或更高级标题之间的块（不持久化状态）。列表正文续行采用悬挂缩进，与首行文本同列。Mermaid 连线端点切线按路由器端口方向收束，箭头不再斜扭。
- 「信息 → 脚本」沿用「关于」的富文本样式，代码块运行语言按字典序（Bash、Batch、C#、CMD、PowerShell、Python）并用表格对齐；常规设置图片子文件夹加系统文件夹选择按钮；所有设置静态文字可选。
- 测试 29/29 通过（默认字体改楷体、调整相关用例；GUI 主窗口先 activateWindow 以稳定依赖焦点的补全用例）。打包：camelliaMd-0.2.4-windows-x64.zip 20,176,466 字节 SHA256 5a6fc07380b03646a13e072d9e274da43659576a9f40c7fb69ed7e39081fc97d；setup.exe 15,915,665 字节 SHA256 4e821fa73fc1c03028e7607ab929543076420c17b72873a46614cc0374815faa。verify.py 通过；空白 313.2ms / 示例 675.8ms，工作集 60.3 / 130.9 MiB。未实机安装。

## 2026-12-24 · v0.2.3 引用/列表渲染、链接补足与行间距

- 按 next.md 收尾：修复多层引用非顶层文本顶格、次级列表缩进过宽（改用正文字体空格宽度）、列表序号进入两位数时保持点与文本对齐；空链接 `[](url)` 直接显示目标并支持 Ctrl+左键用默认程序打开；行内代码上下边框留白；组件样式新增「段落 · 行间距（通用）」倍率（存 view/lineSpacing，默认 1.15，预览走 CSS line-height）；运行 bash 优先用 Git Bash（System32 的 WSL 桩无法按 Windows 路径打开临时脚本）；空窗口或空文档直接在当前窗口打开。alt 框选回归渲染、弹窗亚克力、Tab 建次级、mermaid 基数样条、信息页脚本区块、点左边选整行由上一轮完成。
- 测试：`tools/qt.cmd ctest --test-dir out/build/release --output-on-failure` 29/29 通过。editor.information 断言更新为链接显示目标；editor.breaks 的 Ctrl+Shift+8 断言改为 trigger()（QTest 在非交互会话下模拟 Shift+数字快捷键不可靠，快捷方式在交互终端复测通过）。
- 打包：`python tools/package.py out/build/release` 与 `python tools/verify.py out/build/release` 通过（含中文路径解压、迁移、集成测试与截图），`python tools/installer.py` 编译安装包。release/camelliaMd-0.2.3-windows-x64.zip 20,167,867 字节，SHA256 1430ad376eb3a4c02e289f5fe899b11b6c17333167233982812fd4c48ed1baba；camelliaMd-0.2.3-windows-x64-setup.exe 15,911,324 字节，SHA256 6b07290736f2e6a052708d15c99e83c3128245365691376e948b2931f03b56cd。空白启动约 421.5 ms、示例约 568.5 ms，工作集约 77 / 131 MiB。未实机执行安装/卸载。

## 2026-12-22 · v0.2.0 编辑、窗口和图片

- 新增 cam.ui:editing 模块和 media.cpp 实现单元。编辑器同步整理普通有序列表、缩进子列表、圈号列表的源码编号；保留代码块、公式中的字面内容。Tab 开关与五种转换、Alt+= 公式插入、AI 标记转换、链接编辑时保持样式。
- 多窗口共享文档内容和保存状态，各窗口保留自己的光标及滚动位置。新建或打开其他文档时保留原窗口。记忆缩放和窗口最大化/全屏状态，实时统计字数并允许切换计数方式；设置返回时复用编辑区域。
- 字体继承模式、首行缩进、统一亚克力颜色选择、完整焦点边框及扁平字体下拉按钮。调整缩放条对齐、补全弹层、长文档空行投影与大纲 Setext 识别。
- 增加本地及剪贴板图片插入，绝对/相对路径补全和图片保存目录设置，网络图片需明确选择下载或链接。图片、公式、流程图支持 PNG/SVG 导出，无效输入提示错误。普通公式字形导出为 SVG 路径，位图转 SVG 时内嵌位图。
- Mermaid 使用原生 Rust 渲染、语法着色、深浅主题节点配色、中文长判断标签自动折行。继续不引入浏览器内核。
- 新增 editor.v020 回归测试，覆盖链接样式、子列表、圈号、Tab 转换、公式插入、共享编辑和保存、图片粘贴、字体继承及缩放恢复。现有测试与新版本交互一致。
- Release 构建及 CTest 29/29 通过；便携包从 ZIP 重新解压并在清理开发环境 PATH 后复测通过。修复构建包装脚本的错误退出码传递，避免错误被当作成功。
- 便携 ZIP 20,128,487 字节，SHA256 3C589880701E8AAA414E57F950134E8551FE8256CED47DEF737B9BC3DE9F69B1；Inno Setup 安装包 15,885,702 字节，SHA256 FF63B26486B7B5D9E67250DBDB1C833D7602ED9706E950DF7D893C3756684D37。安装器已编译，未实际安装/卸载。
- 两次本地解压测量空白窗口工作集约 56.4–59.2 MiB，示例约 57.0 MiB，原始测量见 out/v0.2.0/metrics.json（最近一次）。网络图片拒绝下载分支已测试，未连接公网验证下载成功路径。SVG 数学字形路径、无效公式拒绝、提示词中 Mermaid 流程图独立渲染均验证通过。


## 2026-12-22 · v0.1.23 源码公开准备

- 原创项目采用 MIT License，README 记录 ChatGPT 的主要开发工作与 yukigamau 的项目发起、设计反馈及维护。增加第三方组件许可说明及生成解析器所需的 Tree-sitter 许可文本。
- 打包脚本在后续构建中将 MIT 正文与第三方许可说明一并放入发行目录。此前已生成的 v0.1.23 二进制文件保持原样。


## 2026-12-22 · v0.1.23 Windows 安装包

- tools/installer.py 使用 Inno Setup 7 编译 tools/setup.iss，默认安装到 64 位 Program Files，提供中文向导、卸载程序和可选桌面快捷方式。注册 11 种扩展名、文件图标、打开方式及默认应用候选，不覆盖用户选择。
- 安装版通过 installed.ini 选择每用户 LocalAppData，便携版仍使用程序旁的 data。卸载保留用户数据。
- CTest 28/28，便携包解压复测和安装脚本编译通过，未实际执行系统安装和卸载。安装包 SHA256 B48AA1F346F3D8BBB89DB262CB0944B6CCF6201C2B8AA2936598D69A61EFDCB7。


## 2026-12-21 · v0.1.22 恢复默认强调色

- 界面默认强调色恢复为 #F486A5，保留新版文件图标和自定义颜色。开始页截图核对了选中条和文件图标。
- Windows x64 Release 构建、CTest 28/28 和便携包解压验证通过。

## 2026-12-21 · v0.1.21 文件图标与强调色

- 新版 camellia-file.png 中 M 色块内部剔除白字后取 RGB 中位数 #E6447C。设置占位文字直接使用主题值，保留自定义颜色。
- 嵌入 camellia-file.ico 的 7 种尺寸，保持应用图标不变。为 RC 增加图标依赖，开始页测试校验文件图标底色与示例图标。
- Windows x64 Release 构建通过，CTest 28/28，逐尺寸核对 EXE 内图标数据通过。tools/verify.py 解压验证通过，发行包 19,939,733 字节。

## 2026-12-21 · v0.1.20 界面模块、编辑投影与山茶花观察簿

- 应用界面统一用 cam.ui 的 25 个 .ixx 接口分区组织，.cpp 按需作为实现单元。cam.document、cam.markdown 继续独立。MicroTeX 兼容头及第三方头按接口要求保留。后续新增或修改应用接口使用 .ixx。
- HTML 高亮、十六进制色块与黑白双描边，遮蔽排版压缩后的原文。行内数学使用 MD4C 源偏移与原生排版，进入或紧邻标记时单独展开，选区与源码模式保留原文。新增示例《山茶花观察簿 · 雨停以后》。
- 默认启用视图与换行标记并持久化，常规可切换双换行，开启时方向键跳过段间空行，圈号独立使用双换行。背景图可停用并保留路径。设置和记录分别迁移到 data/settings、data/histroy，保留旧文件。未保存文件禁用保护与移动。
- tools/qt.cmd cmake -S . -B out/v0.1.20 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build out/v0.1.20 -j 6，tools/qt.cmd ctest --test-dir out/v0.1.20 --timeout 45 --output-on-failure，28/28 通过。新增 editor.projection，窗口尺寸测试覆盖侧栏开关。人工核对源码色块、HTML 表格下沿、同段多公式和按钮状态截图。尚未穷举复杂嵌套及所有缩放组合。
- python tools/package.py out/v0.1.20 和 python tools/verify.py out/v0.1.20 通过，含中文路径解压、独立旧版模拟迁移与界面验证。release/camelliaMd-0.1.20-windows-x64.zip 共 19,932,423 字节，SHA-256 dda285fd4bd3be5bd016138e1a0d0ca81df580d0abe6e81c5a3700be2b587817。开始页启动 443.88 ms，示例 389.99 ms，空闲工作集 59.39 / 60.17 MiB。未清缓存，截图与 metrics.json 在 out/v0.1.20。
- 本机对照测试发现单个 ✿ 字形也能引起较高工作集。将演示文末装饰改为 HTML 数字引用 ⑤ 后复测。未限制用户文档字符，特殊字形触发的内存开销仍可能存在。测试日志在 out/glyph20.log 和 out/mem20.log。

## 2026-12-21 · v0.1.19 表格编辑、文件信息、编码与 HTML 预览

- Markdown 表头回车进入单元格，支持点击、Tab、插入行列和退出。表头使用磨砂背景，底栏沿用工具栏设置。开始页本地打开移到第三项，信息页显示两种字数和磁盘信息，包含保护、移动与编码操作。缩放菜单支持手动输入。
- 文件移动支持文档目录树内的普通相对路径资源，需确认清单，默认复制。文件保护为 Windows 只读属性。编码转换先回读检查字符，再原子替换。修复重新打开时清空搜索词的问题。
- 空标签链接保留源文，HTML 表格标题移至表格上方。独立脚本块由用户点击后在独立 Qt QJSEngine 进程中预览，限制 128 MiB 和 2.5 秒，仅提供基础 DOM 模拟，不支持完整网页。在自带示例以外用 ① 到 ㊿ 验证输出。仅对可信内容使用。新增 Qt6Qml 和 Qt6Network 运行库，未引入浏览器内核。
- CMake 3.28+，cam.document 和 cam.markdown 改为 C++23 命名模块，Qt 界面保留头文件。VS 开发命令关闭遥测。tools/qt.cmd cmake -S . -B out/v0.1.19 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build out/v0.1.19 -j 6，tools/qt.cmd ctest --test-dir out/v0.1.19 --timeout 45 --output-on-failure，27/27 通过。新增 core.encoding 与 editor.information。跨盘移动和完整浏览器 DOM 未验证。
- python tools/package.py out/v0.1.19 和 python tools/verify.py out/v0.1.19 通过。release/camelliaMd-0.1.19-windows-x64.zip 共 19,913,631 字节，SHA-256 56ab5cd22a7b5245ff1a449eb6f189dd2847d819a8c6b181acbbea61dc3dffb9。开始页启动 554.95 ms，示例 388.69 ms，空闲工作集 58.73 / 54.07 MiB。未清缓存。截图与 metrics.json 在 out/v0.1.19。

## 2026-12-21 · v0.1.18 开始页、表格、圈号与 HTML

- 无参数启动和工具栏打开进入开始页，包含空白文档、示例、本地打开和历史。统一补全滚动条、二级菜单和阅读恢复提示背景，调整设置焦点、Hex 与字体页。
- 管道表头回车生成分隔行和首行，圈号按列表样式续写至 ㊿。MD4C 和 Qt 支持常用 HTML 与制表符实体。限制为安全标签与部分样式，多行块最多 128 行、8192 个 UTF-16 单元，不执行脚本。
- tools/qt.cmd cmake -S . -B out/v0.1.18 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build out/v0.1.18 -j 6，tools/qt.cmd ctest --test-dir out/v0.1.18 --timeout 45 --output-on-failure，25/25 通过。新增 editor.start，检查开始页、Hex、撤销、续号、HTML 及实体。
- python tools/package.py out/v0.1.18 和 python tools/verify.py out/v0.1.18 通过。release/camelliaMd-0.1.18-windows-x64.zip 共 16,819,042 字节，SHA-256 114517126107282208389e540b3f91ccfc80eaf232644ceac6c55feae1c886d9。开始页启动 485.87 ms，示例 358.53 ms，空闲工作集 56.95 / 53.79 MiB。未清系统缓存，截图与 metrics.json 在 out/v0.1.18。

## 2026-12-21 · v0.1.17 主题切换、公式补全与任务框

- 常规设置分隔线及快捷键顶对齐，外观使用窗口图标。跟随系统默认开启，原有明暗配置保留。主题切换复用主样式，深浅色组件分别保存。字体框点击展开且支持输入筛选，选中项、背景明暗滑块和数值框使用强调色；工具栏图标灰阶及禁用色。
- 代码块描边跟随行内代码，渲染态任务框可切换与撤销。成对美元和反斜线公式标记内可补全常用命令。MicroTeX 通过 PNG 元数据返回基线，行内公式依正文 x 高度对齐。150% 示例公式与中文下沿差距由 5 像素变为 1 像素。
- tools/qt.cmd cmake -S . -B out/v0.1.17 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build out/v0.1.17 -j 6，tools/qt.cmd ctest --test-dir out/v0.1.17 --timeout 45 --output-on-failure，24/24 通过。新增 editor.controls，覆盖任务框、补全、字体点击筛选和主题开关。未更改系统主题做系统级实测。
- python tools/package.py out/v0.1.17 与 python tools/verify.py out/v0.1.17 通过。release/camelliaMd-0.1.17-windows-x64.zip 共 16,807,984 字节，SHA-256 1ccd1bbec62d7ca6a03b894af2e46f8a502711480fccde6e5a3d2cf1e3234319。解压启动空白 470.95 ms，示例 327.72 ms，空闲工作集 54.44 / 53.61 MiB。未清系统缓存，截图与 metrics.json 在 out/v0.1.17。

## 2026-12-21 · v0.1.16 视图侧栏、弹出层与换行重绘

- 从 output/imagegen/camellia-file.ico 复制文件图标到 resource 并嵌入 EXE，取 M 底色 #F486A5 作默认强调色。源码、视图和换行标记选中时保持强调色；深浅主题变化时刷新图标和弹出层。设置页显示标志、文件名和保存状态，快捷键分栏，历史表头和滚动条轨道透明。
- Ctrl+反斜杠展开视图。文件页按当前文档定位，未命名时使用系统文档目录。.. 后优先显示 Markdown，其他文件使用系统图标或通用文件图标。双击或 Enter 按文本打开，不注册系统文件关联。
- 引用前缀要求 > 后接空格或 Tab，行内代码有同色描边。文档内容变化后在下一帧绘制前重建可见预览，避免先清空再异步显示。菜单和下拉框复用窗口内容的模糊、着色与细颗粒，不提供开关。弹出层采样于打开时，不实时刷新窗口外背景。
- tools/qt.cmd cmake -S . -B out/v0.1.16 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build out/v0.1.16 -j 6，tools/qt.cmd ctest --test-dir out/v0.1.16 --timeout 45 --output-on-failure。旧蓝色断言已改成玫红，最终 23/23 通过。新增文件浏览、换行后首帧、切换主题、下拉框和标题栏检查，核对短窗口透明滚动条及表头截图。
- python tools/package.py out/v0.1.16 和 python tools/verify.py out/v0.1.16 通过。release/camelliaMd-0.1.16-windows-x64.zip 为 16,799,385 字节，SHA-256 89f740512f15663f1db0795dd77a2f4c7f25cf92273f25f0eadc68799ce83d4d。中文路径解压，空白首次启动 444.63 ms，示例 387.26 ms，空闲工作集 52.09 / 53.77 MiB。未清系统缓存。150% 缩放及中文输入预览丢失 0。截图与 metrics.json 见 out/v0.1.16。

## 2026-12-21 · v0.1.15 路径补全、编辑样式与软件图标

- 工具栏与历史标签统一悬浮线及选中强调色，修复 ¶ 图标离开后着色。组件操作移到分隔线下，携带 Qt 简体中文翻译。使用 resource/camellia.ico，已从解压版 EXE 提取并检查图标。未更改文件关联。
- 已保存文件的相对链接支持文件与目录混排、方向键、Tab、Esc 和撤销。连续列表按首项顺排，引用线连续，回车续写。保留 Markdown 标准的空格规则。编辑段落显示源码标记并保留行内样式。统一函数颜色，移除引用、行内代码和 Mermaid 底色。
- cmake -S . -B out/v0.1.15 -G Ninja -DCMAKE_BUILD_TYPE=Release，cmake --build out/v0.1.15 -j 6，ctest --test-dir out/v0.1.15 --timeout 45 --output-on-failure（通过 tools/qt.cmd 运行）。最初 editor.breaks 有间歇失败，离屏连续 10 次通过，最终 Windows 23/23 通过，原因未确定。
- python tools/package.py out/v0.1.15 和 python tools/verify.py out/v0.1.15 通过。release/camelliaMd-0.1.15-windows-x64.zip 共 16,658,882 字节，SHA-256 5cdcfa12a3e540a7cd77bbd1a9e14e738b4743861a169453435b5b1a4eef362b。中文路径解压运行，空白首次启动 461.27 ms，示例 345.2 ms，空闲工作集分别为 53.81、53.01 MiB，未清系统缓存。截图和 metrics.json 在 out/v0.1.15。
- 限制：未命名文档没有相对路径基准。列表顺排针对相邻同缩进同分隔符的项目，复杂嵌套列表未全面覆盖。

## 2026-12-21 · v0.1.14 界面字体、关于页和 LaTeX 分隔符

- 在 out/v0.1.14 新目录执行 tools/qt.cmd cmake -S . -B out/v0.1.14 -G Ninja -DCMAKE_BUILD_TYPE=Release、tools/qt.cmd cmake --build out/v0.1.14 --target camelliaRender sitter core_tests diagram_probe -j 8、tools/qt.cmd cmake --build out/v0.1.14 -j 6。新增示例后重新配置复制 examples/ai-math.md。
- 字体由 src/ui_font.h 统一管理。仅设置应用级字体时 editor.fontmath 复现返回按钮仍保留旧字体，改为同步更新已有控件的字体族并保留字号、字重和图标。未安装字体回退到 Microsoft YaHei UI 或系统默认。设置页去除确定与取消，返回和关闭保存，Esc 撤销。关于页添加系列说明和两个链接。自动化实际点击链接并拦截激活事件检查目标，没有启动外部程序或访问远端。
- src/tex_marks.h 在解析副本上识别反斜杠圆括号和方括号。独立公式支持单行、多行及分隔符与内容同行，编辑和保存仍用原始文档。回归覆盖 6 个公式的渲染、转义、代码、源码切换、Shift+Enter 和撤销、保存后原文。新增测试 tools/qt.cmd ctest --test-dir out/v0.1.14 -R editor.fontmath --timeout 45 --output-on-failure 通过。最终 tools/qt.cmd ctest --test-dir out/v0.1.14 --timeout 45 --output-on-failure 通过 22/22，22.76 秒。
- python tools/package.py out/v0.1.14 和 python tools/verify.py out/v0.1.14 通过。release/camelliaMd-0.1.14-windows-x64.zip 共 16,443,890 字节，SHA-256 28b9033f57649016f40eccd939585cb6fa8b5c1f6b3ee86fd3cc5d470becab28。系统 PATH 启动解压后的空白与示例文档，首次可见且输入空闲 433.58 / 374.08 ms，未清系统文件缓存。工作集 49.82 / 51.39 MiB，专用提交 18.23 / 18.74 MiB。解压副本验证含 6 个公式，错误 0。见 out/v0.1.14/metrics.json、portable-typeface.png、portable-about.png、portable-formulas.png。限制仍为 MicroTeX 命令集，仓库地址按预留链接提供。后续可在仓库创建后验证外部页面。

## 2026-12-21 · v0.1.13 标题栏、搜索、自动保存和背景

- 设置与历史仍在可执行文件旁的 camelliaMd.ini 和 camelliaMd.ini.history.json。未修改旧版本个人数据。标题栏包含自动保存、保存、撤销、重做、文档名、已保存状态、搜索和三个窗口按钮。设置移到第二行最左。设置页使用开关，正文交互保持不变。
- 搜索使用 MD4C 提供的源字节位置映射到 Qt UTF-16 选区。支持跨标记、链接文字、中文、上一处和下一处、源码模式。光标落入匹配块会显示相应源码。默认每 10 分钟自动写回已命名的已修改文档，跳过未命名文档和外部更改的文件。亚克力使用多次分离模糊、饱和度调整、主题染色及细微噪声，图片与参数即时预览，取消撤回，状态栏延续背景。
- 在新目录运行 tools/qt.cmd cmake -S . -B out/v0.1.13 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build out/v0.1.13 --target camelliaRender sitter core_tests diagram_probe -j 8，tools/qt.cmd cmake --build out/v0.1.13 -j 6。原 20 项回归通过。新增 tools/qt.cmd ctest --test-dir out/v0.1.13 -R editor.caption --timeout 45 --output-on-failure 通过。最终 tools/qt.cmd ctest --test-dir out/v0.1.13 --timeout 45 --output-on-failure 通过 21/21，用时 18.54 秒。
- 检查最大化后可用屏幕右上角命中关闭按钮、关闭悬浮红色像素、顶部按钮关闭、实际跨标记搜索、背景即时增删和取消、底栏像素、默认定时 600000 ms、缩短定时器到 80 ms 实际写盘、停用、外部更改保护、间隔跨窗口读取。测试使用临时文件。未等待完整十分钟，未测多显示器或 Windows 原生贴靠菜单。亚克力只处理指定图片，不采集窗口后的桌面。
- python tools/package.py out/v0.1.13 和 python tools/verify.py out/v0.1.13 通过。release/camelliaMd-0.1.13-windows-x64.zip 共 16,437,876 字节，SHA-256 1e2e85911f78264a668f7149bb4eb5db9cdf8ae058bfcaf3faf16842fd22ccec。系统 PATH 下实际解压启动，空白和示例首次可见且输入空闲分别 368.70 / 327.71 ms，未清系统缓存。静置后 5 次采样中位数，工作集 49.77 / 51.32 MiB，专用提交 18.24 / 18.78 MiB，均为默认无图片背景。示例渲染 3 项、错误 0，150% 文字像素差异 0，预编辑状态丢失 0。详见 out/v0.1.13/metrics.json、portable-caption.png、portable-acrylic.png 和 out/verify13.log。下一步可补多屏拖动与系统贴靠测试。

## 2026-12-21 · v0.1.12 外观、阅读记录及交付目录

- 根目录下 17 个旧构建目录和构建日志归入 out/legacy/，旧记录中原有 build-* 路径按此查找。旧 CMake 缓存含绝对路径，只用于留档。0.1.0 至 0.1.7 的 ZIP 移至 release/。从旧暂存目录按原打包参数重建 0.1.8 至 0.1.11，逐个比对 metrics.json 记录的 SHA-256，完全相同才写入 release/。发布脚本使用 out/ 下的版本目录，打包和验证根据 CMake 项目版本定位 ZIP。
- 新建空目录构建。tools/qt.cmd cmake -S . -B out/v0.1.12 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build out/v0.1.12 --target camelliaRender sitter core_tests diagram_probe -j 8，tools/qt.cmd cmake --build out/v0.1.12 -j 6。修复中文 /showIncludes 前缀误解码导致 Ninja 漏掉头文件依赖的问题。曾遇 QFile 缺少头文件和纯字体样式导入失败，已修正并重测。
- 返回和确定应用设置，取消及 Esc 放弃。界面字体与组件字体支持子串检索，组件样式 JSON 按主题导入导出。外观新增强调色、按路径读取背景图、明暗和四区独立模糊。滚动条贴右侧，向下滚动收起顶部空隙。阅读记录含绝对路径、首个可见文本块及折行偏移、UTC 关闭时间与收藏。支持从右侧提示继续、自动跳转和 JSON 合并。
- GUI 回归使用临时配置和文档，实际点选字体、模拟鼠标悬浮与按键、检查截图像素、关闭重开、收藏、组件与历史序列化。单独测试命令 tools/qt.cmd ctest --test-dir out/v0.1.12 -R editor.preferences --timeout 45 --output-on-failure。
- 最终 tools/qt.cmd ctest --test-dir out/v0.1.12 --timeout 45 --output-on-failure 通过 20/20，16.77 秒。修复历史悬停后新增像素检查，¶ 悬浮使用指定强调色。python tools/package.py out/v0.1.12 和 python tools/verify.py out/v0.1.12 通过。release/camelliaMd-0.1.12-windows-x64.zip 共 16,425,000 字节，SHA-256 d6851a4c6331faf0be8c49f199958946323ba473f5c773b56c435e748551f1b4。含 65 份许可相关文件，无个人设置和历史。
- 实际解压后以系统 PATH 启动空白和示例，首个可见窗口且输入空闲分别 404.88 / 337.74 ms。未清系统文件缓存。静置 6 秒后 5 次采样中位数，空白工作集 49.02 MiB、专用提交 17.55 MiB，含公式和流程图的示例工作集 50.32 MiB、专用提交 17.75 MiB。示例渲染进程退出，源文件未改变。解压副本使用 Qt Test 驱动，150% 缩放像素差异 0，预编辑状态丢失 0。详见 out/v0.1.12/metrics.json、portable-history.png、portable-resume.png、portable-wallpaper.png 和 out/verify.log。
- 限制与下一步：图片按路径引用，亚克力是本地图片模糊加主题色。阅读位置依赖原文块号，外部插删会改变对应内容。未手动验证各输入法候选窗、原生文件对话框及多显示器切换。后续可覆盖这些场景并测试多实例历史合并。

## 2026-12-21 · v0.1.11 设置导航与副标题位置

- 设置页使用圆圈左箭头返回。左侧导航及组件列表统一选中和悬停样式，底部命令去除按钮背景、对齐文字并添加分隔线。新建副标题 U 追加在整个子树之后，保留六级禁用和一次撤销。
- 新目录 tools/qt.cmd cmake -S . -B build-0111 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build build-0111 --target camelliaRender sitter core_tests diagram_probe -j 8，tools/qt.cmd cmake --build build-0111 -j 6。修正 QPen 参数，截图发现悬停竖线未显示后改为跟踪列表视口鼠标事件。tools/qt.cmd ctest --test-dir build-0111 --timeout 30 --output-on-failure 最终通过 19/19，20.53 秒。检查选中和悬停像素、移出、返回、嵌套子节、文末插入和撤销。
- python tools/package.py build-0111、python tools/verify.py build-0111 通过。build-0111/camelliaMd-0.1.11-windows-x64.zip 共 16,390,360 字节，首次解压启动 786.24 ms（未清系统缓存），空白和示例工作集 50.60 / 49.59 MiB，专用提交 18.49 / 17.35 MiB。详见 build-0111/metrics.json、portable-settings.png 和 portable-appearance.png。深色侧栏已对照截图，浅色适配沿用深色文字，后续可补浅色侧栏像素回归。


## 2026-12-21 · v0.1.10 源码、大纲、设置

- 行尾双空格与分段均显示 ↵。Ctrl+/ 保留所有原始文字和空行，以正文大小显示源码。Ctrl+\ 切换左侧大纲。大纲沿用各级标题和行内格式，支持返回前言、层级线、跳转、整节编辑、折叠与级别筛选。右键菜单保留字母助记键，不含打印。新建副标题位于本节正文后、首个子节前，六级禁用。升降级包含子树，超过六级时禁用降级。
- Ctrl+, 打开窗口内设置，左侧选择常规、界面字体、组件样式、关于。界面字体独立保存。取消及 Esc 不保存。组件颜色可选择色块或手输十六进制值。组件样式属于进入设置时的主题。
- 新目录执行 tools/qt.cmd cmake -S . -B build-0110 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build build-0110 --target camelliaRender sitter core_tests diagram_probe -j 8，tools/qt.cmd cmake --build build-0110 -j 6。初测 Esc 返回失败，添加窗口快捷键和焦点处理后重测。tools/qt.cmd ctest --test-dir build-0110 --timeout 30 --output-on-failure 通过 19/19，20.41 秒。editor.navigation 覆盖源码切换、前言、跳转、整节选择、调整层级、移动、删除、前后插入、撤销、折叠展开、六级禁用和 U、H+2 键盘操作。editor.appearance 覆盖内嵌设置、字体隔离、保存、恢复默认和取消。
- python tools/package.py build-0110、python tools/verify.py build-0110 均通过。build-0110/camelliaMd-0.1.10-windows-x64.zip 共 16,386,819 字节。解压首次启动 688.32 ms（未清系统缓存），空白及示例静置工作集 48.46 / 50.18 MiB，专用提交 16.77 / 17.53 MiB。见 build-0110/metrics.json 及 portable-outline.png、portable-source.png、portable-menu.png、portable-settings.png、portable-appearance.png。
- 已知边界：大纲处理独立 ATX 和单行 Setext 标题，复杂容器嵌套及多行行内标记的识别有限。Setext 升降级会转换为 # 标题。未逐一手测真实输入法和多屏切换。后续扩展嵌套文档语料。


## 2026-12-20 · v0.1.9 段落标记修正

- 普通正文单换行显示 ¶，段内 Markdown 硬换行显示 ↓，双换行分段只在前一行绘制 ↵。显示开关只重绘，不再展开空行。手动换行箭头按可见文字宽度定位。光标或选区进入空白行时仍可编辑原文。
- tools/qt.cmd cmake -S . -B build-019 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build build-019 --target camelliaRender sitter core_tests diagram_probe -j 8，tools/qt.cmd cmake --build build-019 -j 6，tools/qt.cmd ctest --test-dir build-019 --output-on-failure 通过 18/18，11.26 秒。新增三种标记像素差异、段距不变、空行无标记和箭头位置测试。
- python tools/package.py build-019 与 python tools/verify.py build-019 通过。build-019/camelliaMd-0.1.9-windows-x64.zip 共 16,356,980 字节。解压后首次启动 356.57 ms（未清系统缓存），空白和示例工作集 47.03 / 48.73 MiB，专用提交 15.93 / 16.65 MiB。截图见 build-019/portable-breaks.png。仍按源码推断换行类型，后续可增加嵌套 Markdown 的识别测试。

## 2026-12-20 · v0.1.8 换行标记

- 工具栏 ¶、设置菜单和 Ctrl+Shift+8 共用开关，默认关闭，保存在便携 INI。开启时展开空行，普通行末显示 ¶，Markdown 手动换行显示 ↵，自动折行不标记。正文 Shift+Enter 补足两个行尾空格并换行，代码和独立公式只换行。开关不改写原文。
- tools/qt.cmd cmake -S . -B build-018 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build build-018 --target camelliaRender sitter core_tests diagram_probe -j 8，tools/qt.cmd cmake --build build-018 -j 6，tools/qt.cmd ctest --test-dir build-018 --output-on-failure 全部 18/18 通过，10.55 秒。editor.breaks 覆盖按键、重开、选区、保存、标记像素、主题、缩放、撤销重做和代码及独立公式例外。
- python tools/package.py build-018、python tools/verify.py build-018 通过。build-018/camelliaMd-0.1.8-windows-x64.zip 共 16,356,110 字节。解压后首次启动 453.89 ms（未清系统缓存），空白及示例工作集 47.34 / 48.67 MiB，专用提交 16.14 / 16.48 MiB。见 build-018/portable-breaks.png 与 metrics.json。
- 旧文件只能按 Markdown 行尾语法识别，无法知道原始按键。渲染中的多行表格和图形不标记内部换行。后续可补更多嵌套 Markdown 语法测试。

## 2026-12-20 · v0.1.7 输入法与组件样式

- tools/qt.cmd cmake -S . -B build-017 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build build-017 -j 8。tools/qt.cmd ctest --test-dir build-017 -R editor.preedit -V 复现旧版 6 次预编辑更新丢失预览 6 次。Qt 将预编辑布局变化作为内容变化通知，原实现清空全部预览。改为在 inputMethodEvent 内保留预览，提交、替换或需要更新时同步重排。修复后 0 次丢失，取消、提交、撤销通过。
- 更多 → 设置 → 组件样式。18 个文本组件可调整文字颜色、字体、粗体和斜体，可预览、取消和单项恢复。深浅主题分别保存。实测发现 Qt 无法解析转义引号包裹的字体名称，改用双引号后自定义标题像素测试通过。代码块指定颜色将覆盖语法配色。公式与流程图保留各自的主题渲染。
- tools/qt.cmd cmake --build build-017 -j 6 和 tools/qt.cmd ctest --test-dir build-017 --output-on-failure 最终通过 17/17，9.38 秒。python tools/package.py build-017 和 python tools/verify.py build-017 通过，含解压启动和副本回归。build-017/camelliaMd-0.1.7-windows-x64.zip 共 16,352,760 字节，首次启动 360.22 ms（未清系统缓存），空白和示例工作集 46.87 / 48.22 MiB，专用提交 15.65 / 16.05 MiB。见 build-017/metrics.json 与 portable-appearance.png。
- 实测通过 Qt 输入法事件重放。尚未操作真实第三方输入法的候选窗口，下一步可用真实拼音及五笔复测候选翻页和连续上屏。

## 2026-12-20 · v0.1.6 编辑区随窗口伸缩

- 删除编辑区 1020 逻辑像素宽度限制和格式化段落的 2000 像素宽度限制。文本布局直接使用可用宽度，保留段落高度与图片尺寸保护。两侧各留 16 逻辑像素，缩放行为不变。
- tools/qt.cmd cmake -S . -B build-016 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build build-016 -j 8，新增测试后以 -j 6 重跑构建，tools/qt.cmd ctest --test-dir build-016 --output-on-failure 通过 15/15，7.83 秒。原生窗口宽度 760 → 1320 → 最大化 1707 → 760，编辑区依次为 728、1288、1675、728。Qt 离屏测试 2560 宽下编辑区 2528，确认格式正文绘制超过 2100 像素。尚未在物理超宽屏复测。
- python tools/package.py build-016 和 python tools/verify.py build-016 通过。build-016/camelliaMd-0.1.6-windows-x64.zip 16,332,328 字节。解压后首次启动 389.39 ms（未清系统缓存），空白及示例静置工作集 46.88 / 48.30 MiB，专用提交 15.89 / 16.09 MiB。解压副本重复验证最大化、还原、复制按钮位置和选区。详见 build-016/portable-maximized.png 与 metrics.json。后续可补跨屏切换。

## 2026-12-20 · v0.1.5 段距、主题与缩放

- 单换行普通行高，段落间的空行收至约 0.45 行，后续连续空行各保留 1 逻辑像素。光标和选区所在空行展开。代码与独立公式内部跳过压缩。更多 → 设置切换青岚和白纸，写入便携目录 camelliaMd.ini。Ctrl + 滚轮调整 50% 至 250%，Ctrl + 0 复位。
- 新建构建目录，tools/qt.cmd cmake -S . -B build-015 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build build-015 --target camelliaRender sitter core_tests diagram_probe -j 8，tools/qt.cmd cmake --build build-015 -j 6，tools/qt.cmd ctest --test-dir build-015 --output-on-failure。调整已压缩空白区的采样点，等窗口显示后再验证主题恢复。最终 13/13 通过，6.45 秒。覆盖连续空行、空行编辑、代码间距、重新打开窗口、深浅公式和流程图、滚轮累计、缩放复位与撤销重做。
- python tools/package.py build-015 和 python tools/verify.py build-015 通过。build-015/camelliaMd-0.1.5-windows-x64.zip 16,332,441 字节。解压后首次启动 445.13 ms，未清系统缓存。空白和示例静置工作集 48.70 / 47.89 MiB，专用提交 17.47 / 16.07 MiB。示例 3 图，0 错误。截图 portable-style.png、portable-light.png、portable-zoom.png 及 metrics.json 均位于 build-015。
- 缩放只对当前窗口生效，主题保存需要程序目录可写。下一步可补真实触控板和多屏缩放测试。

## 2026-12-20 · v0.1.4 青岚墨底

- 将青岚.css 的配色移植到 Qt 原生绘制、MicroTeX 和 Mermaid，保持现有字体和 Visual Studio 风格语法高亮（改用深色主题）。单换行保留正常行高，段落之间的空白行额外留约 0.3 行。围栏和独立公式内部跳过段距处理，不改写源码。
- 新目录 tools/qt.cmd cmake -S . -B build-014 -G Ninja -DCMAKE_BUILD_TYPE=Release。diagram 是导入库，改用 cmake --build build-014 --target camelliaRender sitter core_tests diagram_probe -j 8 成功。两次构建重叠导致 C1083，等待前一构建结束后单独执行 tools/qt.cmd cmake --build build-014 -j 6 成功。tools/qt.cmd ctest --test-dir build-014 --output-on-failure 通过 13/13，4.58 秒。新增暗色像素、段距、空格分隔行及原文不变断言。
- python tools/package.py build-014 与 python tools/verify.py build-014 通过。build-014/camelliaMd-0.1.4-windows-x64.zip 共 16,322,632 字节。解压后首次启动 365.44 ms（未清系统缓存），空白和含公式流程图示例静置工作集 48.84 / 47.90 MiB，专用提交 17.16 / 15.98 MiB。示例 3 张图，错误 0，150% 字形差异 0。详见 build-014/metrics.json、portable-style.png 和 portable-ui.png。
- 主题固定，不加载任意 CSS。当前软换行保留视觉换行，逐行解析的跨行强调仍有限制。下一步可补跨行 Markdown 语义和真实输入法测试。

## 2026-12-20 · v0.1.3 文档界面

- 参考 Word 的工作区、文档页、工具栏和状态栏，保留连续滚动。滚动条从编辑区 Base/Text 调色板取色。围栏代码加浅底和圆角边框，避开已成功绘制的流程图。正文紧贴代码块或两个代码块相邻时，布局额外留白，原文不变。
- 新目录执行 tools/qt.cmd cmake -S . -B build-013 -G Ninja -DCMAKE_BUILD_TYPE=Release，先构建 camelliaRender core_tests sitter diagram_probe，再执行 tools/qt.cmd cmake --build build-013 -j 6 和 tools/qt.cmd ctest --test-dir build-013 --output-on-failure。MSVC x64 Release 最终 13/13 通过，4.26 秒。新增 editor.style 测边框、浅色轨道、相邻间距、格式快捷键及撤销重做。
- python tools/package.py build-013 和 python tools/verify.py build-013 通过。build-013/camelliaMd-0.1.3-windows-x64.zip 共 16,317,104 字节。实际解压后首次启动至窗口可见且输入空闲 284.53 ms，未清系统缓存。空白和公式流程图示例静置工作集 46.83 / 48.14 MiB，专用提交 15.52 / 15.83 MiB。示例渲染进程已退出。解压副本复测图像 3 张、错误 0，150% 字形对比差异 0。详见 build-013/metrics.json 和 build-013/portable-style.png。
- 限制与后续：格式按钮仅处理单行 Markdown，暂未做分页。中文输入以 Qt 输入法事件测试，后续可补真实输入法与多屏切换测试。

## 2026-12-20 · v0.1.2 代码块与滚动条

- 围栏首行右侧添加复制按钮，复制内容保留制表符及空行，排除围栏。代码字体 Consolas，非 ASCII 沿用正文中文字体。四空格制表位，保留 Tab 字符。按 Visual Studio 浅色主题分组着色，支持 C++ 跨行注释。类型与函数使用词法和上下文估计，不提供编译器级语义分析。右侧滚动条使用蓝色渐变、圆角滑块和三角箭头。
- tools/qt.cmd cmake -S . -B build-012 -G Ninja -DCMAKE_BUILD_TYPE=Release，tools/qt.cmd cmake --build build-012 -j 6，tools/qt.cmd ctest --test-dir build-012 --output-on-failure。12/12 通过，4.36 秒。隔离剪贴板测试覆盖中文、空行和不等长围栏，Windows 窗口实测代码 Tab 与四个空格均为 35.1875 逻辑像素，检查了滚动箭头与代码配色。
- python tools/package.py build-012、python tools/verify.py build-012 通过。包 build-012/camelliaMd-0.1.2-windows-x64.zip 共 16,308,407 字节。解压后首次启动 367.71 ms，空白/示例静置工作集 44.53/45.82 MiB。已优化字体回退，测试数据见 build-012/metrics.json，截图见 build-012/portable-code.png。

## 2026-12-20 · v0.1.1 MSVC 字体修复

已切换 Qt 6.12.1 msvc2022_64 + VS 18 x64。原来把格式化段落光栅化为固定 2 倍位图，现保留 QTextDocument，在视口上使用当前屏幕的绘制设备直接画字。图片、数学公式和流程图仍为位图。MSVC 适配包括 Rust DLL 导入库、Tree-sitter 的 C11 选项、兼容不完整类型的 XML 子节点容器、NOMINMAX 和运行库打包。

- tools/qt.cmd cmake -S . -B build-msvc -G Ninja -DCMAKE_BUILD_TYPE=Release 配置成功。首次编译出现上述 MSVC 兼容错误，修复后 tools/qt.cmd cmake --build build-msvc -j 6 成功。
- tools/qt.cmd ctest --test-dir build-msvc --output-on-failure 通过 10/10，用时 3.63 秒。以本机 150% 为基准调节 QT_SCALE_FACTOR，运行 gui_tests.exe --dpi，实际 100/125/150/175/200% 的测试文字二值化轮廓差异均为 0。只比较格式化行中未加样式的相同前缀，不代表粗体、斜体字形应和常规字相同。截图 build-msvc/type-*.png。跨物理屏幕拖动未实测。
- python tools/package.py build-msvc 和 python tools/verify.py build-msvc 通过。build-msvc/camelliaMd-0.1.1-windows-x64.zip 共 16,294,812 字节。真实解压启动，副本界面测试与字体复测通过。首次启动 425.86 ms，空白与示例静置工作集 43.55/45.52 MiB。日志 msvc-final.log、build-msvc/metrics.json。旧版 ZIP 保留。无需另装依赖。

## 2026-12-20 · v0.1 Release 实测

Windows 11 x64。本次在原目录继续开发。没有 Git 元数据，未覆盖外部第三方源码，未推送或发布。上次缺依赖的问题已解决。开发和复测入口见 README.md。

### 构建与修复

1. 核对 C:/Qt/6.12.1/mingw_64 以及 C:/code/thirdParty 下的 MicroTeX-master 和 tree-sitter-master。Qt 为 MinGW 套件。应用与 Qt 用 MinGW 15.1 x64，Rust 用 MSVC x64 生成 C ABI DLL。应用为 C++23，MicroTeX 依赖按 C++17 编译。通过 Qt XML 适配读取资源。MicroTeX 实测绘制 E=mc²、积分、分数、根号，并覆盖无效输入。
2. 将 bridge/Cargo.toml 对齐本机 mermaid-rs-renderer 0.3.1，生成 Cargo.lock。tools/dev.cmd cargo test --offline --manifest-path bridge/Cargo.toml --release 通过 1/1。改为 cdylib 后 tools/dev.cmd cargo build --manifest-path bridge/Cargo.toml --locked --offline --release 成功。Qt 将 Rust SVG 渲染为含中文节点的流程图。
3. 使用用户提供的 tree-sitter.exe 0.27.3 执行 generate --abi 14，为 cpp、python、javascript 生成项目自编的轻量语法，与源码树内的运行库一起编译。高亮按行处理，不是完整语言语义分析。
4. 开发目录 build-dev 先后跑通 8 个核心和渲染测试、9 个含界面的测试。截图发现深色系统下默认预览文字对比度过低，已显式指定颜色并增加像素断言。首次打包 CMakeCache 本地编码报错，已修复后重跑。初版示例工作集 120.36 MiB，隔离测试定位到任务框字符和中文行内代码字体回退。改为绘制任务框、复用正文字体、按文本宽度分配预览图后复测。
5. 最终命令 tools/release.cmd build-final。从不存在的构建目录执行 Ninja Release，构建 104 步。CTest 9/9，3.94 秒。完整输出 build-final.log，逐项记录 build-final/Testing/Temporary/LastTest.log。脚本调用 tools/package.py 和 tools/verify.py。每次重新发布请换用空白新路径。

### 验收记录

| 项目 | 实测范围 |
|---|---|
| 文件与编辑 | 新建、中文路径、严格 UTF-8、BOM、混合换行、尾空格、只读冲突模拟、原文件字节保留、输入法预编辑与提交中文及 emoji、撤销重做、关闭取消和另存副本。中文输入通过 Qt 输入法事件注入，未手动操作搜狗五笔候选窗口。 |
| 同区即时显示 | QPlainTextEdit 原文直接编辑，非活动行覆盖绘制。验证光标切换、点击图表进入源码、跨块选区、撤销历史及保存状态。没有双栏和浏览器。 |
| 语法与回退 | 常用文字样式、任务项、表格、相对路径图片、行内与独立公式、中文流程图、三门语言高亮。缺图、无效公式及错误图表显示源文且可以继续输入。 |
| 便携包 | build-final/camelliaMd-0.1.0-windows-x64.zip（19,152,268 bytes，18.27 MiB）。包含运行库、平台插件、字体、许可证和 examples/sample.md。解压至含中文和空格的新路径，PATH 仅保留 Windows 和 System32，清除 Qt/CMake 等环境变量。实际启动 ZIP 内程序两次，确认主窗口、进程退出码和示例未变。在解压副本加入测试程序和 Qt6Test.dll 复跑界面测试，渲染资源 3 个，错误 0。未在另一台干净 Windows 机器测试。 |
| 性能 | 数据来自 build-final/metrics.json。首次进程启动到可见主窗口且 WaitForInputIdle 成功，不含全部异步渲染，未清系统磁盘缓存。每次启动后约 6 秒开始、间隔 250 ms 采样 5 次，取中位数，采样时渲染子进程已退出。 |

| 文档 | 首窗可交互 ms | 静置工作集 MiB | 私有提交 MiB |
|---|---:|---:|---:|
| 空白（解压后首次） | 410.99 | 42.96 | 14.74 |
| 示例（第二次启动） | 205.15 | 45.16 | 14.62 |

SHA-256 c97ad95d67832ec6a7963804b1bc9834cb1ef984453211f9c1e0cfa1bca04715

### 已知边界与下一步

以物理行、代码围栏、公式和表格为编辑单位。嵌套语法、复杂行内命中位置和超大文档未系统覆盖。公式命令和 Mermaid 语法是子集。相对路径图片限同目录或子目录。代码高亮对跨行注释、三引号和模板字符串有局限。未做物理输入法、重启清缓存后的整机冷启动或长期压力测试。下一轮优先做真实五笔候选框、超长文档滚动和渲染缓存压力回归。

---

## 历史检查点（以下阻塞已解除）


初始目录为空，git status --short 报非 Git 工作树。没有磁盘 AGENTS.md。未初始化 Git、未发布。
VS 18 Community / MSVC x64，CMake 4.3.1，Cargo 1.97.1。MD4C 0.6.0 来自本机 C:/code/thirdParty，连同 LICENSE.md 纳入 third_party。

## 第一关（未通过）

- git clone --depth 1 https://github.com/NanoMichael/MicroTeX.git third_party/MicroTeX 失败，无法解析 github.com。
- cargo info mermaid-rs-renderer --config net.retry=0 无法解析 index.crates.io。
- cargo fmt --manifest-path bridge/Cargo.toml 成功。cargo test --release --offline --manifest-path bridge/Cargo.toml 缓存缺少 mermaid-rs-renderer。Rust FFI 与 Qt SVG 探针尚未编译。
- 未验证 MicroTeX、Rust Mermaid 的编译和嵌入。不可计作已完成。

## Windows x64 实测检查点

首次 Ninja 配置触发 cl C1902（Debug 试编译生成 PDB 失败）。改用 Release 试编译，两个干净目录都通过 MSVC 19.52.37032 的 C/C++ 编译器检测。未修改系统设置。

在项目根目录运行以下命令。tools/dev.cmd 为本机 VS 18 Community 初始化 x64 环境。

```powershell
.\tools\dev.cmd cmake -S . -B build-check -G Ninja -DCMAKE_BUILD_TYPE=Release -DCAMELLIA_CORE_ONLY=ON
.\tools\dev.cmd cmake --build build-check
.\tools\dev.cmd ctest --test-dir build-check --output-on-failure
.\tools\dev.cmd cmake -S . -B build-app-check -G Ninja -DCMAKE_BUILD_TYPE=Release
```

前三条成功，独立核心 Release CTest 6/6，0.14 秒。日志在 build-check/Testing/Temporary/LastTest.log。日常复测 .\tools\core.cmd 也通过 6/6。第四条完整配置失败，缺少 Qt6Config.cmake。未找到本机 Qt SDK，其他项目缓存引用的 C:/Qt/6.10.0/msvc2022_64 不存在。未发现可用的 MicroTeX 源码或 Tree-sitter 本机开发依赖。重试 git ls-remote 和 cargo test --manifest-path bridge/Cargo.toml --release --config net.retry=0 仍然 DNS 失败。cargo fmt --manifest-path bridge/Cargo.toml --check 通过。

|验收|当前证据|
|---|---|
|1 文件与交互|部分。core.bytes、edits、invalid、file 通过。UTF-8 BOM、混合换行、尾空格、中文路径、表情、无效输入、锁定目标时保留原文件。未编辑输出与原文件字节一致，编辑后换行采用首个换行风格。未做 GUI、输入法、撤销重做和未保存提醒。|
|2 即时编辑|未实现。|
|3 语法与渲染|部分。core.markup 与 core.sample 验证 MD4C 识别标题、粗体、行内及独立公式和 mermaid/cpp/python/javascript 围栏。未实测图形渲染、错误回退或高亮。|
|4 便携包|未通过。当前 CMake 仅含核心、测试和待验证的 Mermaid 探针。还没有应用可执行目标、完整许可证集合、便携 ZIP 或解压启动测试。|
|5 性能|未测。CTest 时间不代表冷启动时间。|

## 恢复开发

1. 需要允许开发环境下载依赖或提供离线 SDK 和源码。Qt 6.5+ MSVC x64 Widgets/Svg、MicroTeX 含资源、mermaid-rs-renderer 0.2.2 与 Cargo 传递依赖、Tree-sitter 及 C++/Python/JavaScript 语法库。保存依赖版本、许可证和 Cargo.lock。
2. 配置 CMAKE_PREFIX_PATH 指向 Qt SDK。先构建 MicroTeX，添加真实公式绘制探针，验证资源相对路径、中文路径、无效公式。跑 Rust 测试及 diagram_probe，验证 Qt SVG 嵌入兼容性。禁止用假渲染替代。
3. 通过后接入 Qt Widgets 编辑闭环，源码作为存储依据，覆盖光标、选区、中文组合输入和撤销。补齐高亮和失败回退。
4. 新目录完整 Release / CTest，打包 Qt 插件、运行库、公式资源、许可证及 examples/sample.md。实际解压离线启动、测量 ZIP、冷启动与空白/示例静置内存。
