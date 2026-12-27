# 介绍

Markdown 使用易读易写的纯文本记录格式，源文件通常以 .md 或 .markdown 为扩展名。它便于版本管理和跨工具迁移，GitHub、GitLab、Gitee、DeepSeek、ChatGPT 等平台都使用 Markdown 编写项目文档。

# 标题

要创建标题，请在单词或短语前面添加井号 (#) 。# 的数量代表了标题的级别。例如，添加三个 # 表示创建一个三级标题 (`<h3>`) (例如：`### My Header`)。

注意，创建标题需要在#和标题名之间加上空格。

在本软件中，标题前面有一个小三角形按钮，可用于收缩、展开该标题下的内容。

打开“视图”，选择“大纲”，可以进行“升级”“降级”“上移”“下移”等操作。

“在前面插入新标题”“在后面插入新标题”插入的都是同级标题。

“新建副标题”会在本标题最后加一个下级标题。

# 段落

要创建段落，如果直接编译源码，请使用空白行将一行或多行文本进行分隔。即真正的换行需要按下换行键两次。但是本软件为“所见即所得”编辑器。这意味着你所写的，马上渲染。

一般不建议使用空格（spaces）或制表符（tabs）缩进段落。

# 换行

在一行的末尾添加两个或多个空格，然后按回车键，即可创建一个换行(`<br>`)。

你实践之后会发现，展现的效果与段落一般无二。如果你更换一个软件，它可能会让使用两个空格的段落凑得更近。本软件一律视作段落，并认为一般是不需要使用两个空格进行换行的。另外，两个空格在视觉上难以看到，尽管在打开了换行显示的情况下，本软件会为三种不同的换行方式进行标注。

## 其他的换行

幸运的是，几乎每个 Markdown 应用程序都支持另一种换行方式：HTML 的 `<br>` 标签。

为了兼容性，请在行尾添加“结尾空格”或 HTML 的 `<br>` 标签来实现换行。

CommonMark 和其它几种轻量级标记语言支持在行尾添加反斜杠 (\) 的方式实现换行，但是并非所有 Markdown 应用程序都支持此种方式，因此从兼容性的角度来看，不推荐使用。不过本软件支持，且使用“↓”来表示此换行，而非双换行的“↲”。

# 强调

通过将文本设置为粗体或斜体来强调其重要性。

## 粗体（Bold）

要加粗文本，请在单词或短语的前后各添加两个星号（asterisks）或下划线（underscores）。如需加粗一个单词或短语的中间部分用以表示强调的话，请在要加粗部分的两侧各添加两个星号（asterisks）。

Markdown 应用程序在如何处理单词或短语中间的下划线上并不一致。为兼容考虑，在单词或短语中间部分加粗的话，请使用星号（asterisks）。

## 斜体（Italic）

要用斜体显示文本，请在单词或短语前后添加一个星号（asterisk）或下划线（underscore）。要斜体突出单词的中间部分，请在字母前后各添加一个星号，中间不要带空格。

## 粗体（Bold）和斜体（Italic）

要同时用粗体和斜体突出显示文本，请在单词或短语的前后各添加三个星号或下划线。要加粗并用斜体显示单词或短语的中间部分，请在要突出显示的部分前后各添加三个星号，中间不要带空格。

星号与下划线可以混用，但是需要保证两边使用对应的符号。如左边使用`**_`，右边需要使用对应的`_**`。

# 引用

要创建块引用，请在段落前添加一个 > 符号。

效果：

> Dorothy followed her through many of the beautiful rooms in her castle.
## 多个段落的块引用
块引用可以包含多个段落。为段落之间的空白行添加一个 > 符号。

```markdown
> Dorothy followed her through many of the beautiful rooms in her castle.
>
> The Witch bade her clean the pots and kettles and sweep the floor and keep the fire fed with wood.
```

> Dorothy followed her through many of the beautiful rooms in her castle.
>
> The Witch bade her clean the pots and kettles and sweep the floor and keep the fire fed with wood.
## 嵌套块引用
块引用可以嵌套。在要嵌套的段落前添加一个 >> 符号。

```markdown
> Dorothy followed her through many of the beautiful rooms in her castle.
>
>> The Witch bade her clean the pots and kettles and sweep the floor and keep the fire fed with wood.
```
> Dorothy followed her through many of the beautiful rooms in her castle.

> > The Witch bade her clean the pots and kettles and sweep the floor and keep the fire fed with wood.
## 带有其它元素的块引用

块引用可以包含其他 Markdown 格式的元素。并非所有元素都可以使用，你需要进行实验以查看哪些元素有效。这里的有效不单单是指本软件中的有效，你需要确保如果你的文档需要发送给他人，他人的软件也可以正确读取。

# 列表

可以将多个条目组织成有序或无序列表。

## 有序列表

要创建有序列表，请在每个列表项前添加数字并紧跟一个英文句点。数字不必按数学顺序排列，但是列表应当以数字 1 起始。

本软件会修改数字，确保其按数学顺序排列，在不使用md软件的情况下也可以正常阅读。

CommonMark 以及其他一些轻量级标记语言允许你使用右括号 ) 作为分隔符（例如：1) First item），但并非所有 Markdown 应用都支持这种写法，因此从兼容性的角度来看，这并不是一个理想的选择。为了保证兼容性，请只使用句点（.）。
本软件除了支持`1.`和`1)`，还支持了`①`，用于扩展用户可用的编号。而且，本软件会数学顺序修改排列序号，再加上`①`之类的序号具有高可读性，故而用户可以毫不犹豫地使用，不用担心其他的md编辑器不支持渲染`①`。

不过，协同修改时，仍不建议使用使用`①`，因为别人的软件未必支持`①`这种非标准语法，而手动编号是一项不优雅的事，本可以用`1.`代替。

## 无序列表

要创建无序列表，请在每个列表项前面添加破折号 (-)、星号 (*) 或加号 (+) 。缩进一个或多个列表项可创建嵌套列表。

注意，这三种符号创建的列表渲染之后是一样的。

一般不建议混用三种符号。不过一般也不会手打符号，软件通常能自动加上列表符号，并保持统一格式。

## 嵌套

列表之中可以嵌套其他的元素，包括在列表中嵌套列表，比如：

1. First item
2. Second item
3. Third item
    - Indented item
    - Indented item
4. Fourth item
# 代码

要将单词或短语表示为代码，请将其包裹在反引号 (`) 中。

一般称呼为行内代码。

当光标在行内代码内时，按下`ctrl+a`，可以全选代码。

## 转义反引号

如果你要表示为代码的单词或短语中包含一个或多个反引号，则可以通过将单词或短语包裹在双反引号(``)中。

如：``Use `code` in your Markdown file.``

## 代码块

要创建代码块，请将代码块的每一行缩进至少四个空格或一个制表符。

    <html>
      <head>
      </head>
    </html>
如果要创建不需要麻烦缩进的代码块，使用*围栏式代码块*：使用在三个反引号包裹代码，如下例——

```python
print("camlliaMd")
```


对于脚本语言，本软件支持直接在本文档中启动运行。

支持的脚本语言请阅读“设置”“信息”“脚本”。

> 运行前确保您信任此段代码，软件不对代码作检查。
# 分隔线

要创建分隔线，请在单独一行上使用三个或多个星号 (`***`)、破折号 (`---`) 或下划线 (`___`) ，并且不能包含其他内容。

注意，这三种符号的渲染看起来是一致的。

# 链接

链接文本放在中括号内，链接地址放在后面的括号中，链接title可选。

超链接Markdown语法代码：`[超链接显示名](超链接地址 "超链接title")`

对应的HTML代码：`<a href="超链接地址" title="超链接title">超链接显示名</a>`

## 给链接增加标题

链接title是当鼠标悬停在链接上时会出现的文字，这个title是可选的，它放在圆括号中链接地址后面，跟链接地址之间以空格分隔。

如下例：

这是一个链接 [Markdown语法](https://markdown.com.cn "最好的markdown教程")。

## 网址和Email地址

使用尖括号可以很方便地把URL或者email地址变成可点击的链接。

```
<https://markdown.com.cn>
<fake@example.com>
```
## 带格式化的链接

[强调](https://markdown.com.cn/basic-syntax/links.html#emphasis) 链接, 在链接语法前后增加星号。
要将链接表示为代码，请在方括号中添加反引号。

如：

I love supporting the **[EFF](https://eff.org)**.
This is the *[Markdown Guide](https://www.markdownguide.org)*.
See the section on [`code`](#code).

## 引用类型链接

引用样式链接是一种特殊的链接，它使URL在Markdown中更易于显示和阅读。参考样式链接分为两部分：与文本保持内联的部分以及存储在文件中其他位置的部分，以使文本易于阅读。

### 第一部分

引用类型的链接的第一部分使用两组括号进行格式设置。第一组方括号包围应显示为链接的文本。第二组括号显示了一个标签，该标签用于指向您存储在文档其他位置的链接。

尽管不是必需的，可以在第一组和第二组括号之间包含一个空格。第二组括号中的标签不区分大小写，可以包含字母，数字，空格或标点符号。

以下示例格式对于链接的第一部分效果相同：

- [hobbit-hole][1]
- [hobbit-hole] [1]

### 第二部分

引用类型链接的第二部分使用以下属性设置格式：

放在括号中的标签，其后紧跟一个冒号和至少一个空格（例如[label]:）。
链接的URL，可以选择将其括在尖括号中。
链接的可选标题，可以将其括在双引号，单引号或括号中。
以下示例格式对于链接的第二部分效果相同：

[1]: https://en.wikipedia.org/wiki/Hobbit#Lifestyle
[1]: https://en.wikipedia.org/wiki/Hobbit#Lifestyle "Hobbit lifestyles"
[1]: https://en.wikipedia.org/wiki/Hobbit#Lifestyle 'Hobbit lifestyles'
[1]: https://en.wikipedia.org/wiki/Hobbit#Lifestyle (Hobbit lifestyles)
[1]: <https://en.wikipedia.org/wiki/Hobbit#Lifestyle> "Hobbit lifestyles"
[1]: <https://en.wikipedia.org/wiki/Hobbit#Lifestyle> 'Hobbit lifestyles'
[1]: <https://en.wikipedia.org/wiki/Hobbit#Lifestyle> (Hobbit lifestyles)

可以将链接的第二部分放在Markdown文档中的任何位置。有些人将它们放在出现的段落之后，有些人则将它们放在文档的末尾（例如尾注或脚注）。

### 兼容性
不同的 Markdown 应用程序处理URL中间的空格方式不一样。为了兼容性，请尽量使用%20代替空格。

# 图片

添加图像，请使用感叹号 (!), 然后在方括号增加替代文本，图片链接放在圆括号里，括号里的链接后可以增加一个可选的图片标题文本。

插入图片Markdown语法代码：`![图片alt](图片链接 "图片title")`。

对应的HTML代码：`<img src="图片链接" alt="图片alt" title="图片title">`

## 链接图片

给图片增加链接，请将图像的Markdown 括在方括号中，然后将链接添加在圆括号中。

[![沙漠中的岩石图片](/assets/img/shiprock.jpg "Shiprock")](https://markdown.com.cn)

# 转义字符语法

要显示原本用于格式化 Markdown 文档的字符，请在字符前面添加反斜杠字符 \ 。

以下列出的字符都可以通过使用反斜杠字符从而达到转义目的。


|Character|Name                                                                                                                                                                            |
|---------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
|\\       |backslash                                                                                                                                                                       |
|`        |backtick (see also [escaping backticks in code](https://markdown.com.cn/basic-syntax/escaping-characters.html#escaping-backticks))                                              |
|\*       |asterisk                                                                                                                                                                        |
|_        |underscore                                                                                                                                                                      |
|{ }      |curly braces                                                                                                                                                                    |
|[ ]      |brackets                                                                                                                                                                        |
|( )      |parentheses                                                                                                                                                                     |
|\#       |pound sign                                                                                                                                                                      |
|\+       |plus sign                                                                                                                                                                       |
|\-       |minus sign (hyphen)                                                                                                                                                             |
|.        |dot                                                                                                                                                                             |
|!        |exclamation mark                                                                                                                                                                |
|\|        |pipe (see also [escaping pipe in tables](https://markdown.com.cn/extended-syntax/tables.html#%E5%9C%A8%E8%A1%A8%E4%B8%AD%E8%BD%AC%E4%B9%89%E7%AE%A1%E9%81%93%E5%AD%97%E7%AC%A6))|
# 内嵌 HTML 标签

对于 Markdown 涵盖范围之外的标签，都可以直接在文件里面用 HTML 本身。如需使用 HTML，不需要额外标注这是 HTML 或是 Markdown，只需 HTML 标签添加到 Markdown 文本中即可。对于 Markdown 涵盖范围之外的标签，都可以直接在文件里面用 HTML 本身。如需使用 HTML，不需要额外标注这是 HTML 或是 Markdown，只需 HTML 标签添加到 Markdown 文本中即可。

本软件还支持直接在本文档内运行简单的`<script></script>`。

出于安全原因，并非所有 Markdown 应用程序都支持在 Markdown 文档中添加 HTML。从这方面来看，本软件对文档的安全保证更低一筹，请确保您使用的md文件未植入病毒，目前没有做病毒查杀的功能。不仅仅是缺乏技术，还缺乏资金，且加入病毒查杀后软件的体积、内存将不受控制。故而软件选择相信安全卫士与您的慧眼。

在 HTML 块级标签内使用 Markdown 语法。例如`<p>italic and **bold**</p>`。在部分软件上，这不起作用。出于兼容性考虑，不建议使用此类语法。

---

以下语法并非标准markdown的内容。（实际上使用三反引号的代码块也不是）下面的是markdown的扩展语法，有的非常有用，有的很少使用。

# 表格

要添加表，请使用三个或多个连字符（---）创建每列的标题，并使用管道（|）分隔每列。您可以选择在表的任一端添加管道。

```markdown
| Syntax      | Description |
| ----------- | ----------- |
| Header      | Title       |
| Paragraph   | Text        |
```

## 对齐

您可以通过在标题行中的连字符的左侧，右侧或两侧添加冒号（:），将列中的文本对齐到左侧，右侧或中心。

```markdown
| Syntax      | Description | Test Text     |
| :---        |    :----:   |          ---: |
| Header      | Title       | Here's this   |
| Paragraph   | Text        | And more      |
```
## 格式化

您可以在表格中设置文本格式。例如，您可以添加链接，代码（仅反引号（`）中的单词或短语，而不是代码块）和强调。

您不能添加标题，块引用，列表，水平规则，图像或HTML标签。但您可以使用表格的HTML字符代码（`&#124;`）在表中显示竖线（|）字符。

# [围栏代码块](#代码块)

# ~~脚注~~

未支持。

# ~~标题编号~~

未支持

# ~~定义列表~~

未支持

# 删除线

您可以通过在单词中心放置一条水平线来删除单词。结果看起来 ~~像这样~~。此功能使您可以指示某些单词是一个错误，要从文档中删除。若要删除单词，请在单词前后使用两个波浪号~~。

# 任务列表

任务列表使您可以创建带有复选框的项目列表。在支持任务列表的Markdown应用程序中，复选框将显示在内容旁边。要创建任务列表，请在任务列表项之前添加破折号-和方括号[ ]，并在[ ]前面加上空格。要选择一个复选框，请在方括号[x]之间添加 x 。

# Emoji表情

有两种方法可以将表情符号添加到Markdown文件中：将表情符号复制并粘贴到Markdown格式的文本中，或者键入*emoji shortcodes*。

未支持后者。

# ~~自动网址链接~~

未支持。

# 公式

行内公式一般使用`$`包裹，如 $\frac a b$。注意，公式使用的语法目前只支持latex。

行间代码一般使用`$$`分行包裹，如：

$$
f(x)=\frac a b
$$

在AI时代，AI并不使用如上方法输出公式，其使用的是`\(\)`和`\[\]`。许多软件并不支持，目前本软件提供了和`$`一样的支持，如：\(\frac a b\)

\[
f(x) = \frac a b
\]

# 视频

Markdown 本身不能直接嵌入视频，但可以使用 HTML，或变通方式（图片+链接）
点击B站的分享图标，然后选择嵌入链接，会获得如下代码：

`<iframe src="//player.bilibili.com/player.html?isOutside=true&aid=114201066479129&bvid=BV1GPX1YpErE&cid=28993847393&p=1" scrolling="no" border="0" frameborder="no" framespacing="0" allowfullscreen="true"></iframe>`

或者

`[![视频预览](https://img.youtube.com/vi/YOUTUBE-ID/0.jpg)](https://www.youtube.com/watch?v=YOUTUBE-ID)`

# 参考

> https://markdown.com.cn/basic-syntax/

