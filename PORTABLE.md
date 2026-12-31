# camelliaMd 0.3.18 · Windows x64

[简体中文](#简体中文) · [English](#english)

## 简体中文

安装版默认位于 `C:\Program Files\camelliaMd`，下文的 `data` 目录位于 `%LOCALAPPDATA%\camelliaMd`。便携版仍使用程序旁的 `data`。安装后可在 Windows「打开方式」中选择 camelliaMd，设为默认后使用其 Markdown 文件图标。在「已安装的应用」中卸载会保留个人数据。

### 0.3.18 更新

将本地 Markdown 或文本文件拖到开始页或编辑区即可打开。已有文档会保留在原窗口，同时拖入多个文档时分别打开。单独拖入图片仍会在编辑区插入图片。

常规设置中的语言选择框改用平面样式，与重启提示留出间距。语言下拉菜单和背景裁剪滑块跟随强调色。

### 0.2.10 更新

- 在「设置 → 常规」切换 English、日本語、简体中文或繁體中文，重启生效。未设置时跟随系统，不支持的语言使用英语。
- 在「界面外观」中，字体选择框位于标签右侧。点击背景图片旁的「裁剪…」可拖动和缩放选框，原图不会改变。
- 主键盘 Ctrl+1～6 设置标题级别，选中多行时可批量修改并一次撤销。
- Ctrl+单击带链接的封面打开视频页。支持 `[![预览](cover.png)](https://example.org/watch)` 和视频标签的 `poster` 属性。B 站播放器可指定 `poster` 或 `cover`，未指定时显示视频链接。

### 0.2.9 更新

- 开始页可打开 Markdown 教程。支持紧凑嵌套引用、缩进代码、C# 高亮、转义字符和中文行内删除线。
- Ctrl + 单击文档内链接跳到标题。光标位于引用链接时按 F12 可跳到定义。哔哩哔哩播放器和 YouTube 预览图通过 Ctrl + 单击在浏览器中打开。
- 表格默认左对齐，分隔行可写成 `:---`、`:---:` 或 `---:`。编辑单元格时可删除数据行或列，保留表头和至少一列。
- 上下移动光标时保留水平位置。双换行模式下退格可一次跨过隐藏空行。

### 0.2.8 更新

- 设置 → 导出提供 HTML、PDF 和 DOCX。单个 HTML 可内嵌本地图片。文件夹打包会转换互相引用的 Markdown，复制相对路径引用的本地文件。外部网址保留为链接。
- PDF 可附带目录页。DOCX 可保留文字样式或清除格式。复杂表格、公式与网页内容可能和编辑器内的效果不同。
- 可为组件单独设置字号或跟随正文。默认正文小四，一级标题二号。默认 1 倍行距相当于旧版 1.5 倍。恢复默认值会一并重置段落设置。
- 点击左侧空隙选中视觉行。修正标题折叠按钮的点击区域、最大化按钮悬停状态。字数默认不含标注，点击字数切换。

### 0.2.7 更新

- 调整 Mermaid 自上而下流程图的分支曲线、标签与箭头落点。适用的独立分支与中间子节点对齐。
- Ctrl+Shift+S 选择 HTML 可导出网页，支持嵌入 Mermaid 流程图。普通图片仍引用原文件。导出不改变正在编辑的文档。
- 成功打开文件即更新最近访问时间。保留上次阅读位置，减少文末输入时的滚动跳动。
- 调整分屏后的最大化按钮交互。中文 Windows 安装时桌面快捷方式名为「山茶花Md」。

### 0.2.6 更新

- 编辑区延伸至工具栏与状态栏，文档边界显示页边标记。图片换行标记靠右下角，段间分隔行在预览中隐藏。
- 调整列表对齐和引用代码块，流程图保留直线段，仅在拐角处平滑过渡。
- 代码块和行内代码中的 Ctrl+A 选中代码内容。设置 → 信息 → 脚本可手动清理专用运行缓存，不清理系统共享依赖。
- 右键菜单移除撤销和重做，保留键盘快捷键。打开文件夹和导出图片增加图标。

### 0.2.5 更新

- 窗口支持 Windows 分屏。大纲可横向滚动，侧栏右上角可直接关闭视图。
- 返回编辑页时恢复滚动位置。继续阅读会同时恢复光标和页面位置。切换背景图片时保留自定义明暗度。
- 编辑段落时保留标题字号、行距和远离光标的图片。源码模式支持首行缩进。按 Ctrl 单击图片可打开原图，右键本地链接可打开所在文件夹。
- 修正网址、图片地址与网页代码粘贴。输入代码围栏后可补全语言，修正 C# 运行配置，运行结束后按任意键退出。
- 表格改用平面边框。在单元格边界按左右方向键可切换单元格。点击文末表格下方可继续输入。
- 保存时将文末连续三个及以上换行缩减为两个。

### 0.2.4 更新

- 链接文字还原 `%20` 等被转义字符。图片来源支持 http(s) 网络地址（含尖括号写法），仅按图片解码、限制大小与重定向，不执行任何脚本。
- 「另存为」「保存」等文件弹窗改用系统文件管理器。设置中组件样式的「行间距(通用)」与「首行缩进（通用）两个字符」对齐调整，首行缩进不应用于引用、代码块和行间公式。
- 行间距（默认 1.25 倍）在源码 / 当前段落编辑状态下同样生效；行内代码首行上边框不再被裁掉。
- 标题前新增展开 / 收缩的小三角；行内信息「脚本」区块改为与「关于」一致的富文本样式、对齐并排序语言列表；常规设置图片子文件夹增加系统文件夹选择。
- 列表换行后的正文与首行正文对齐（悬挂缩进）。
- 多层引用与列表的绘制、Mermaid 连线端点切线按端口方向收尾。

### 0.2.3 更新

- 按住 Alt 单击可添加或移除光标。按住 Alt 竖直拖动可在相同横向位置放置多行光标，横向拖出宽度则按实际字形位置框选。进入源码模式后可以连续输入、退格、删除或粘贴，Esc 返回单光标。
- 独立图片居中显示。图片与源码切换时重新计算滚动范围。Mermaid 流程图使用基数样条平滑绕行连线。
- 在「设置 → 开始」右键历史记录，选择「打开文件位置(I)」可在文件资源管理器中定位文档。
- 移除首行自动缩进选项。保存状态仍显示在标题栏，左下角不再重复提示。

### 0.2.1 新功能

- 按住 Alt 拖动鼠标进入源码模式并框选。输入、剪切、复制、粘贴或删除会作用于选中的各行。Esc 退出框选。
- 选中文字后按 Tab 缩进整行，按 `*` 或 `$` 包裹选区。在代码块内还可输入左括号或引号包裹选区。
- 粘贴 Word 或网页内容时，编辑器根据剪贴板中的 HTML 转换为 Markdown。部分标签保留为 HTML，复杂排版可能发生变化。
- 图片子文件夹默认使用 `.images`，保存在 `data/settings/camelliaMd.ini`。移动文档时会递归检查链接的 Markdown 文件，遇到同名目标会先列出冲突并停止。
- 在开始页右键历史记录可只读打开、复制路径、移除收藏或移除记录。选择删除文件并确认后，文件会移至回收站。
- Python、C#、batch、PowerShell、bash、cmd 代码块支持「运行」。保存文档后，确认警告会在文档目录打开控制台，以当前用户权限运行临时脚本。只运行你信任的代码。需自行安装对应环境，C# 需要支持 `dotnet run --file` 的 SDK。

- 编辑窗口侧栏的「新建窗口」可打开同一份文档。各窗口有独立的光标与滚动位置，文本内容同步，任一窗口保存后同步保存状态。打开或新建另一份文档时保留原文档所在窗口。
- 底栏显示实时字数，点击切换是否统计 Markdown 标注；记忆上一次关闭窗口的缩放与最大化/全屏状态。
- 工具栏「Tab」开关决定输入实际制表符或四个空格。「转换 Tab」通过标题栏选择正文或代码块的缩进转换，也可转换正文行中的 Tab 为 HTML 数字实体。
- Alt+=（或「公式」）在行首、空行插入独立公式，行中或行末插入行内公式。「转换公式」可将 AI 风格括号标记转换为美元标记，保留代码块和行内代码中的文字。
- 有序列表及圈号列表的续写同步整理原文中的编号；缩进 Tab 或四个空格可建立下级序列。
- 组件样式支持跟随正文或界面字体，采用互斥开关，也可指定单独字体。
- 粘贴本地图片时优先插入相对路径（未保存文档或不同盘符则使用绝对路径）。粘贴剪贴板图片时输入 PNG 文件名，未保存的文档需先保存。网络图片可选择下载或仅插入链接，下载受大小与时间限制。图片保存目录可在「常规」中设置。
- 图片、公式及 Mermaid 图表右键菜单提供 PNG/SVG 导出。原始位图导出 SVG 时以嵌入位图的方式保存，不执行自动矢量描摹。渲染无效时提示错误。

### 日常使用

- 默认打开大纲和换行标记，重启时恢复各自的开关状态。常规 → 文档 → 双换行默认开启。按 Enter 插入段间空行，方向键跳过段间分隔行，额外的空行保持可见。普通列表、引用、代码、独立公式保留各自的换行规则。圈号续写始终用双换行。
- 公式旁有正文时，在同一段落内输入仍保留远处的行内公式。光标紧邻标记、移入或点击公式时显示其原文。源码模式保留所有标记。
- HTML 标签、属性、属性值和实体分别着色。十六进制色值前绘制带黑白描边的色块，支持 RGB、RGBA、RRGGBB 和 RRGGBBAA。色块不会写入文档。
- 直接启动或点击工具栏「打开」进入「开始」。可选空白文档、教程、最近、收藏夹或「打开本地文件」。带文件路径启动时直接进入编辑器。
- 在单独一行输入 `|甲|乙|丙|` 后按 Enter，自动生成表格分隔行和空数据行，直接编辑首个单元格。Tab / Shift+Tab 切换，Enter 在下方加行，Ctrl+Shift+→ 在右侧加列，也可以点「＋ 行」「＋ 列」。Ctrl+Enter 离开表格。Ctrl+/ 切换源码。
- 行首 ① 至 ㊿ 使用列表样式，回车续写并保留圈号后的空白习惯。空项回车退出，㊿ 后停止续号。
- Markdown 预览支持常用 HTML 标签（粗斜体、上下标、换行、列表、表格等）和字符实体。`&#9;` 与 `&#x9;` 按制表符显示，代码内保留字面形式。空标题链接保留源码。独立的 `<script>` 块只在点击「预览脚本」时交给 camelliaScript.exe。只对信任的内容使用，支持基础元素创建、追加与 innerHTML，不支持完整网页布局或外部脚本。预览不会写回文档。

- 「信息」显示磁盘大小、非空白字符数（含标注和去标注）、文件日期与本地路径操作。保护文档切换 Windows 文件只读属性。移动可携带目录树内以相对路径引用的普通文件，默认复制，指定剪切会再次确认。父目录、绝对路径、远程资源及符号链接不跟随移动。同名文件不覆盖。
- 底栏编码按钮可选择重新打开或转换保存，复用上方搜索框筛选。支持 UTF-8、UTF-8 BOM、UTF-16 LE/BE、GB18030、GBK、Big5、Windows-1252。转换会保存当前内容，不能无损表示时停止。无 BOM 的旧编码文件请按实际编码打开。
- 点击底栏百分比可输入 50% 至 250% 或恢复 100%。底栏跟随标题栏亚克力选项。选择新背景图时深色默认 −50，浅色默认 +50，之后仍可手动调整。

- 新配置默认跟随系统主题。关闭「跟随系统」后可手动切换深色模式。旧配置保留原有明暗选择。点击字体框展开候选列表，直接输入可以筛选。
- 在成对的 `$…$`、`$$…$$`、`\(…\)` 或 `\[…\]` 内输入反斜杠可补全常用 LaTeX 命令。↑↓ 选择，Tab 确认，Esc 关闭。
- 点击渲染后的任务框可切换 `- [ ]` 与 `- [x]`，Ctrl+Z 撤销。
- 视图的「文件」页默认列出文档目录，未命名文档使用系统文档目录。双击或按 Enter 打开，双击 .. 返回上级。Markdown 文档优先显示，其余项目按名称排列。文件按文本打开，不会运行外部程序。
- 默认强调色为玫红 #F486A5。清空自定义颜色即可恢复。弹出菜单和下拉框使用打开时的窗口内容生成亚克力背景。
- 引用使用「> 正文」，标记后留空格或 Tab。行内代码显示与文字同色的边框。
- 在已保存的文档中输入 `[](./`、`![](./` 或 `[](../` 可补全相对路径。文件和文件夹按名称混排，↑↓ 选择，Tab 插入，Esc 关闭。选中文件夹后可以继续补全下一级。网页链接不触发补全。
- 引用和列表按 Enter 续写，空项再按 Enter 退出。连续有序列表按首项编号顺排，保留原文件中的标记。编辑段落时显示 Markdown 标记并保留行内样式。
- 标题栏左侧可切换自动保存，右侧控制窗口。双击空白处可最大化或还原。常规设置中可调整自动保存间隔，默认开启，每 10 分钟保存一次已修改且已有路径的文件。未命名文件需先手动保存。磁盘内容与打开或上次保存时不同会跳过自动保存，请检查后另存为。
- Ctrl+F 聚焦标题栏搜索框。默认搜索可见文字，可跨粗体、斜体和链接标记。点击放大镜切换为搜索源码。Enter 或 F3 前往下一处，Shift+Enter 或 Shift+F3 前往上一处，Esc 返回编辑器。匹配范围在原文中定位，选区可能包含中间的标记。
- 配置保存在 data/settings/camelliaMd.ini，阅读记录保存在 data/histroy/history.json。升级时退出程序并保留 data 目录。从旧版升级可将 camelliaMd.ini 和 camelliaMd.ini.history.json 放在新版程序旁，首次启动自动复制到新目录，保留原件，不覆盖新配置。背景图片可单独停用，保留原路径和亮度。
- Ctrl+/ 切换源码模式。源码和实时渲染共用同一文档，源码显示原始标记与空行，字号统一为正文大小。
- Ctrl+\ 切换左侧「视图」。在大纲页单击标题跳转，首标题前有正文时用 ↑ 返回开头。标题支持粗体、斜体、<u>下划线</u> 和链接。大纲字号跟随正文，颜色和字体采用当前主题的组件样式。
- 大纲右键菜单支持升级 M、降级 T、上移 V、下移 N、前插 B、后插 A、新建副标题 U、删除 D、选择整节 S、全部展开 E、全部折叠 C、显示级别 H。新建副标题追加到当前节及其所有子节之后，位于下一同级或更高级标题之前。整节操作包含下级标题，Ctrl+Z 可撤销。六级标题不能新建副标题。
- LaTeX 支持 \(x^2\) 行内公式与 \[E=mc^2\] 独立公式。方括号形式支持多行，保留原有美元符号语法。见 examples/ai-math.md。
- 设置中的界面字体即时预览，找不到字体时回退到 Microsoft YaHei UI 或系统界面字体。正文默认跟随界面字体，大纲与其他组件默认跟随正文，也可以独立配置。信息页的「关于」可打开本地 licenses 文件夹，仓库链接指向 GitHub 项目主页。
- Ctrl+, 打开窗口内设置。点击左上角返回箭头或关闭窗口保存，Esc 放弃本次改动。深浅主题分别保存组件样式，可通过 JSON 导入导出。字体框可输入名称的一部分搜索。
- 界面外观可设置界面字体、强调色和背景图片。图片按原路径读取，移动便携版时需重新指定路径。亚克力用本地图片模糊和主题色叠加实现。明暗滑块支持左右键微调。
- 历史记录按绝对路径保存到 data/histroy/history.json，包含文件位置、关闭时间和收藏状态。点击星标切换收藏。导入时合并收藏并保留较新记录。默认打开到顶部，可点击右上角提示继续阅读，或启用自动恢复。清空后，当前文件下次关闭时会重新记录。分享便携目录前请移除个人配置与记录。

工具栏「¶」、设置 → 显示换行标记或 Ctrl+Shift+8 可切换换行标记，默认开启并记住选择。双换行分段显示 ↵，中间的空行隐藏。普通单换行显示 ¶，行尾双空格换行显示 ↵，反斜杠换行显示 ↓。自动折行不标记。标记仅供查看，不写入文件。

正文中 Shift+Enter 在下一行增加四个空格缩进，代码和独立公式内部按普通换行处理。已有文件根据源码判断标记，无法还原历史按键。渲染中的表格、独立公式和流程图不显示内部源码换行。

左上角「设置 → 组件样式」可分别设置正文、六级标题、引用、列表、加粗、斜体、粗斜体、删除线、链接、行内代码、代码块、表头、表格正文的文字颜色、字体、粗体和斜体。颜色可用取色器或 #RRGGBB。选中组件可单独恢复默认值。返回后写入data/settings/camelliaMd.ini，深浅主题独立。按 Esc 放弃此次更改。

代码块手动指定文字颜色时使用统一颜色，恢复此项默认值可重新启用语法配色。公式和流程图由独立渲染器生成，沿用主题。样式不写入 Markdown。

完整解压后双击 camelliaMd.exe。可将 UTF-8 文件拖到程序图标上打开，或按 Ctrl+O 进入「开始」选择本地文件或教程。无需联网、安装 Qt、Rust 或 Node。

- 在同一行选中文字，按 Ctrl+B 加粗或 Ctrl+I 设为斜体，再按一次取消。工具栏也支持删除线和行内代码。没有选区时会插入成对标记。
- 左上角「设置」切换深色、浅色。主题保存在data/settings/camelliaMd.ini。Ctrl + 滚轮缩放 50% 到 250%，Ctrl + 0 恢复 100%。缩放仅对当前窗口生效。
- 单换行紧排，连续空行收为段间留白。光标进入空行或选中空行时展开，原文和代码内部空行保持不变。
- Ctrl+N 新建，Ctrl+S 保存，Ctrl+Shift+S 另存为，Ctrl+Z 撤销，Ctrl+Y 重做。
- 光标所在行或选区展示源码。单击公式或流程图可编辑，移开光标后重新渲染。
- 使用 $...$ 或单独成行的 $$ 定界数学公式。流程图使用 mermaid 围栏，首行为 flowchart 或 graph。
- 点击代码块首行右侧的「复制」，只复制围栏内的内容，保留空行与缩进。代码使用四空格宽的制表位，保存时保留 Tab 字符。
- 高亮围栏名为 cpp、python、javascript，也支持 c++、cxx、py、js。C++ 配色参考 Visual Studio 深浅色主题。类型和函数基于词法与上下文识别，复杂模板、原始字符串等可能不完整。
- 支持标题、引用、列表、表格、文字样式、链接文字及文档目录下的相对路径图片。预览网络图片会请求远程地址，保存到本地需另行选择。
- 以物理行为基本编辑块，复杂嵌套、跨行语法、特殊 TeX 宏与部分 Mermaid 扩展可能无法完整显示。失败时可继续编辑原文。未修改时保留原文件字节，编辑后按原文首个换行符统一换行。
- camelliaRender.exe 是按需启动的本地绘制助手。请保留 res、平台插件、DLL 和 licenses 目录。

保留源文件的换行。段内软换行按普通行高显示，段间第一条空行隐藏，额外空行保留，可切换源码模式编辑分隔行。代码围栏和独立公式不增加段距。

在「设置」中切换深色和浅色。便携设置保存在data/settings/camelliaMd.ini。Ctrl + 滚轮缩放 50% 至 250%，Ctrl + 0 恢复 100%，滚动条取色跟随编辑区。代码块带圆角边框和复制按钮。顶部工具栏支持撤销、重做和单行 Markdown 格式切换（Ctrl+B、Ctrl+I、删除线、行内代码）。

## 项目许可

camelliaMd 的原创代码采用 MIT License，完整文本见安装目录中的 `LICENSE`。主要代码、构建脚本和测试由 ChatGPT 协助实现，yukigamau 提出需求、设计方向并维护项目。第三方组件独立授权，详见 `licenses/THIRD_PARTY_NOTICES.md`。

## 第三方组件

Qt 6.12.1 Core / Gui / Widgets / Svg / Qml / Network 及插件动态链接，许可与组件清单见 licenses/Qt。可用相同 ABI 的兼容库替换，允许为调试这些库的修改而进行必要的逆向工程。Qt 源码 https://download.qt.io/archive/qt/6.12/6.12.1/submodules/ 。MSVC 运行库 来自 Microsoft Visual C++ Redistributable。

MD4C、MicroTeX、Tree-sitter 和 mermaid-rs-renderer 的许可证见 licenses。MicroTeX 字体许可见 res/fonts/licences 和 res 下的语言子目录。Rust 依赖许可按 crate 名和版本分列。

---

## English

### Install, launch and upgrade

- **Installer.** The default location is `C:\Program Files\camelliaMd`. Personal data lives in `%LOCALAPPDATA%\camelliaMd\data`. Select camelliaMd in Windows **Open with** and set it as the default to use its Markdown file icon. Uninstalling from Installed apps preserves personal data.
- **Portable.** Extract the entire ZIP to a writable directory and run `camelliaMd.exe`. Keep the DLLs, plugins, helpers, `res` and `licenses` together. Settings and history live in `data` beside the executable. Reading local documents requires no network connection or separate installation of Qt, Rust or Node.js.
- **Upgrade.** Close the app and back up `data`. Extract a new portable version into a fresh folder and copy `data` back. Older `camelliaMd.ini` and `camelliaMd.ini.history.json` files placed beside the executable are copied on first use without overwriting existing settings. Remove personal data before sharing a portable copy.
- **Start writing.** Launch with a file path or drag a UTF-8 file onto the program icon. Ctrl+O opens Home, where you can start a blank document, open the Chinese tutorial, revisit recent files and favorites, or browse local files.

### New in 0.3.18

Drop local Markdown or text files onto Home or the editor to open them. Existing documents stay open, and each additional file opens in a separate window. Dropping an image alone into the editor still inserts it.

The flat language picker has more space beside the restart hint. The language menu and background crop slider follow your accent color.

### New in 0.2.10

- Select English, Japanese, Simplified Chinese or Traditional Chinese under **Settings → General → Language**. Restart to apply. With no saved choice, the app follows the system language and falls back to English.
- In **Appearance**, the UI font picker sits beside its label. Choose a background, click **Crop…**, drag the frame and use the wheel to zoom. The crop leaves the original file unchanged.
- Use Ctrl+1 through Ctrl+6 on the number row to set a heading level. Select multiple lines for a batch change and undo it with one Ctrl+Z.
- Ctrl+click a linked thumbnail to open the video page. Use `[![Preview](cover.png)](https://example.org/watch)` or a `video` tag with `poster`. Bilibili embeds support `poster` and `cover`. Without a thumbnail, the editor displays a link.

### Editing and navigation

| Shortcut | Action |
| --- | --- |
| Ctrl+N / Ctrl+S / Ctrl+Shift+S | New, save, save as |
| Ctrl+Z / Ctrl+Y | Undo, redo |
| Ctrl+B / Ctrl+I | Toggle bold or italic on one line. With no selection, insert paired markers. |
| Ctrl+/ | Switch between live editing and uniformly sized source text in the same document |
| `Ctrl+\` | Show or hide the outline and file sidebar |
| Ctrl+Shift+8 | Toggle visual break marks |
| Ctrl+F | Search visible text. Click the magnifier to search source. |
| Enter or F3 / Shift+Enter or Shift+F3 | Next or previous match. Esc returns to editing. |
| F12 | Jump from a reference link to its definition |
| Alt+= | Insert display math at the start of a line, inline math elsewhere |
| Ctrl+mouse wheel / Ctrl+0 | Zoom from 50% to 250% or reset to 100% |
| Ctrl+, | Open settings. Use the back arrow to save or Esc to discard changes. |

Move into a paragraph to reveal its Markdown. Click an equation or flowchart to edit its source. Move away to render it again. Distant inline equations can stay visible as you type. Click the left margin to select a visual line. The toolbar also toggles strikethrough and inline code.

**Multiple cursors.** Alt+click adds or removes a cursor. Alt+drag vertically places aligned cursors, and dragging horizontally as well selects a rectangle using glyph positions. Type, paste, cut, copy, backspace or delete across lines in source mode. Esc returns to one cursor. Tab indents selected lines. Type `*` or `$` to wrap a selection. In code, opening brackets and quotes also wrap selections.

**Outline and files.** Click a heading to jump, use the triangle to fold it, or use the up arrow to reach text before the first heading. The outline menu can promote (M), demote (T), move up/down (V/N), insert before/after (B/A), add a subheading (U), delete (D), select a section (S), expand/collapse all (E/C) or change visible levels (H). Section operations include descendants and support undo. A new subheading follows the existing subtree. Level six has no children. The Files view starts in the document folder or the system Documents folder. Double-click or press Enter to open a file as text. Double-click `..` to go up.

**Windows and search.** New Window opens the same document with a separate cursor and scroll position. Edits and save state stay synchronized. Opening or creating another document preserves the original window. The status-bar count can include or exclude Markdown markup. Visible-text search crosses formatting and link markers, so a source selection may contain markup.

### Paragraphs, lists and tables

- Double breaks are enabled by default. Enter starts a paragraph, and arrow keys skip its hidden separator. Additional blank lines stay visible. Use source mode to edit separators. Shift+Enter adds four spaces on the next body line and inserts a normal newline inside code or display math.
- Break marks are display-only. A single newline shows ¶, a paragraph break or two trailing spaces show ↵, and a backslash break shows ↓. Automatic wrapping has no mark. Rendered tables, display equations and flowcharts hide internal source breaks.
- Enter continues a list or quote. Press Enter on an empty item to exit. Use a tab or four spaces for a sublist. Ordered lists follow the first number. Circled lists run from ① through ㊿ and use double breaks. Click a task box to switch between `- [ ]` and `- [x]`. Use `> ` followed by text for a quote.
- Type `|A|B|C|` on its own line and press Enter to create the separator and first row. Tab and Shift+Tab move between cells. Enter adds a row, Ctrl+Shift+Right adds a column and Ctrl+Enter exits. Arrow keys cross cell boundaries. Delete data rows or columns while retaining the header and at least one column. Alignment defaults to left. Use `:---`, `:---:` or `---:` for left, center or right alignment.

### Math, code and HTML

Use `$…$` or `\(…\)` for inline math, and standalone `$$` lines or `\[…\]` for display math. See `examples/ai-math.md`. Type a backslash inside paired delimiters to complete a LaTeX command. Use the arrow keys, Tab and Esc to navigate, confirm or dismiss. The conversion tool changes bracket delimiters to dollar signs outside code. Use a fenced `mermaid` block beginning with `flowchart` or `graph` for flowcharts.

Fenced code supports language completion and highlighting for C++, C#, Python, JavaScript and Mermaid. Common aliases include `cpp`, `c++`, `cxx`, `py` and `js`. Ctrl+A inside a code span or block selects its contents. Copy excludes the fences and retains indentation. Tabs occupy four spaces. The Tab switch controls whether typing inserts tabs or spaces. The conversion menu handles prose and code separately and can replace tabs inside prose with `&#9;`.

**Run only trusted code.** Save the document before running Python, C#, batch, PowerShell, Bash or cmd blocks. After confirmation, the temporary script runs from the document directory with your account permissions. Install the relevant runtime, including an SDK supporting `dotnet run --file` for C#. Press any key when finished. The script section of Info can clear the app’s own runtime cache without deleting shared dependencies.

Common HTML elements and entities are supported. `&#9;` and `&#x9;` display as tabs outside code. Color swatches beside RGB, RGBA, RRGGBB and RRGGBBAA values are visual only. A standalone `<script>` block runs only when you explicitly preview it with `camelliaScript.exe`. The helper supports basic element creation, appending and `innerHTML`. It does not implement full browser layout or external scripts. Preview does not write back to the document.

### Images, links and export

- Paste from Word or the web to convert clipboard HTML to Markdown. Some tags remain HTML and complex layouts may change. Paste local images as relative paths when possible. Unsaved files and different drives may require absolute paths. Save the document before naming a pasted clipboard PNG. The default image subfolder is `.images`, configurable under General.
- Previewing remote images or posters requests their URLs. You can save an image locally or insert its link. Downloads have size, time and redirect limits. Ctrl+click an ordinary image to open it, or an internal link to jump to a heading. Right-click a local link to open its folder.
- In a saved document, type `[](./`, `![](./` or `[](../` to complete local paths. Use the arrow keys, Tab and Esc. Selecting a folder lets you continue into it.
- Right-click images, equations or Mermaid diagrams to export PNG or SVG. Bitmap images remain embedded bitmaps in SVG. **Settings → Export** offers HTML, PDF and DOCX. Single-file HTML can embed local images. Folder export converts linked Markdown files and copies relative local resources, leaving web URLs as links. PDF can include a contents page. DOCX can preserve or clear formatting. Complex tables, equations and HTML may look different after export.

### Settings, files and recovery

- Under **Appearance**, filter fonts by typing. Missing fonts fall back to Microsoft YaHei UI or a system font. New profiles follow the system theme. Clear the accent field to restore `#F486A5`. Backgrounds load from the original path, so you may need to select the image again after moving the app. Blur uses a local image and theme tint. Brightness defaults to −50 in dark mode and +50 in light mode for a new image.
- **Styles** stores separate light and dark settings and supports JSON import and export. Set font, size, color, bold and italic for body text, headings, quotes, lists, inline formatting, links, code and table cells. Components can inherit font settings. Reset a custom code text color to restore syntax colors. Styles do not change the Markdown file.
- Autosave defaults to every ten minutes for changed documents with a path. Save new files manually first. If the disk copy changed externally, autosave skips it. Review the file and use Save As. Unedited files retain their bytes. Edited files follow the first newline style, and three or more trailing newlines are reduced to two.
- Click the encoding in the status bar to reopen or convert a file. Supported formats include UTF-8 with or without BOM, UTF-16 LE/BE, GB18030, GBK, Big5 and Windows-1252. Conversion stops if the target cannot represent all characters. Choose the actual encoding for legacy files without a BOM.
- **Info** shows file size, character counts, dates and path actions. Protection changes the Windows read-only attribute. Moving a document can copy relative files within its directory tree, including linked Markdown resources. Cutting requires confirmation. Parent paths, absolute paths, remote files and symlinks are excluded. Conflicts stop the move.
- Settings use `data/settings/camelliaMd.ini`. Reading positions, absolute paths, timestamps and favorites use `data/histroy/history.json` (spelling as stored). Click the star to toggle favorites. History import merges favorites and keeps newer records. Resume reading from the prompt or enable automatic restoration. Right-click a recent entry to open it read-only, copy its path, locate it or remove the entry. Confirmed file deletion moves the file to the Recycle Bin.

### Changes in earlier 0.2 releases

| Version | Highlights |
| --- | --- |
| 0.2.9 | Home tutorial, nested quotes, indented code, C# highlighting, reference navigation, table alignment and deletion, improved vertical cursor movement |
| 0.2.8 | HTML, PDF and DOCX export, per-component font sizes, revised line spacing, margin selection and character counts |
| 0.2.7 | Mermaid branch routing, HTML export with diagrams, reading position and window snapping fixes |
| 0.2.6 | Page edges, break marks, code selection, list alignment and script cache cleanup |
| 0.2.5 | Windows snapping, reading position restoration, language completion, image handling and table navigation |
| 0.2.4 | Remote images, decoded link labels, heading folding, hanging indents and improved flowchart connectors |
| 0.2.3 | Multiple cursors, rectangular selection, centered images and file location shortcuts |
| 0.2.1 | Shared document windows, rich paste, script execution, image management, math conversion, list continuation and export of rendered artwork |

### Limits and licenses

The editor works primarily with physical lines. Complex nesting, multiline constructs, unusual TeX macros, C++ syntax and some Mermaid extensions may render incompletely. Source remains editable if rendering fails. Keep `camelliaRender.exe` with the application.

Original code is MIT-licensed. See `LICENSE`. ChatGPT assisted with the main code, build scripts and tests. yukigamau set the requirements and design direction and maintains the project. See `licenses/THIRD_PARTY_NOTICES.md` for third-party terms.

Qt 6.12.1 Core, Gui, Widgets, Svg, Qml, Network and plugins are dynamically linked. ABI-compatible replacements are allowed, as is reverse engineering necessary to debug modifications to these libraries. See `licenses/Qt` and the [Qt source archive](https://download.qt.io/archive/qt/6.12/6.12.1/submodules/). Microsoft supplies the Visual C++ Redistributable. See `licenses` for MD4C, MicroTeX, Tree-sitter, mermaid-rs-renderer and individual Rust crates. Font licenses are in `res/fonts/licences` and language-specific resource folders.
