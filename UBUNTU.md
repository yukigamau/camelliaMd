# camelliaMd · Ubuntu 24.04 x64

[简体中文](#简体中文) · [English](#english)

## 简体中文

## 使用便携包

将本地 Markdown 或文本文件拖到开始页或编辑区即可打开。已有文档会保留在原窗口，同时拖入多个文档时分别打开。单独拖入图片仍会在编辑区插入图片。

将 tar.gz 解压到有写权限的 Linux 目录，在其中运行 `./camelliaMd`。请完整保留 lib、plugins、res 和 examples。程序使用旁边的 data 目录保存配置。首次运行时如果缺少中文字体，可安装 `fonts-noto-cjk`。在 WSL2 下需启用 WSLg。

使用系统窗口边框和 Qt 字体回退。运行代码需要 x-terminal-emulator 和相应的解释器。Python 使用 python3，Bash 使用 bash，C# 使用支持文件运行的 dotnet，PowerShell 使用 pwsh。Windows 批处理仅 Windows 版提供。Ctrl + 单击视频链接使用系统浏览器，编辑器不执行 iframe。

## 从源代码构建

下列命令适用于已安装 Qt 6.12.1 Linux Desktop、Qt CMake/Ninja 和 Rust 的 WSL2。Qt 需要 Widgets、Svg、Network、Qml、Test 和 QtCore 私有头文件。使用已有的 MicroTeX-master、tree-sitter-master 源码目录。首次 Cargo 构建可能联网获取锁定版本的依赖。

```bash
sudo apt update
sudo apt install -y build-essential clang-18 clang-tools-18 libglvnd-dev libegl-dev libxkbcommon-x11-0 libxcb-cursor0 fonts-noto-cjk patchelf xterm
cd /mnt/c/code/vs/camelliaMd
bash tools/ubuntu.sh build
bash tools/ubuntu.sh test
bash tools/ubuntu.sh run
bash tools/ubuntu.sh package
```

可用 `QT_ROOT` 和 `DEPS` 覆盖默认目录 `~/Qt/6.12.1/gcc_64` 与 `/mnt/c/code/thirdParty`。用 `JOBS` 调整默认并发数 4。默认构建目录为 `out/ubuntu-x64`。如跨文件系统编译较慢，先设置 `export BUILD_DIR="$HOME/build/camelliaMd"`，后续步骤在同一终端执行。

每一步的日志写入 `out/ubuntu-操作名.log`。test 运行核心测试、图表与公式探针和一组离屏编辑器测试。package 检查共享库和渲染器，生成 `release/0.3.18/ubuntu/camelliaMd-0.3.18-ubuntu24.04-x64.tar.gz`。发布前还需在目标桌面验证中文输入、文件保存、主题和脚本启动。

---

## English

### Run the portable build

Drop local Markdown or text files onto Home or the editor to open them. Existing documents stay open, and each additional file opens in a separate window. Dropping an image alone into the editor still inserts it.

Ubuntu 24.04 x64 support is experimental. From the directory containing the downloaded archive, run the following commands in a writable Linux location.

```bash
tar -xzf camelliaMd-0.3.18-ubuntu24.04-x64.tar.gz
cd camelliaMd-0.3.18-ubuntu24.04-x64
./camelliaMd
```

Keep `lib`, `plugins`, `res`, `examples` and the translation files together. Settings live in `data` beside the executable. Install `fonts-noto-cjk` if Chinese glyphs are missing. WSL2 requires WSLg for the desktop UI. The app uses system window borders and Qt font fallback.

Code blocks require `x-terminal-emulator` and the appropriate runtime. Use `python3` for Python, `bash` for Bash, `pwsh` for PowerShell and a .NET SDK that supports file-based execution for C#. Windows batch files run only on Windows. Ctrl+click opens video links in the system browser. The editor does not execute embedded iframes.

### Build from source

These commands assume WSL2 with Qt 6.12.1 Linux Desktop, Qt’s CMake and Ninja tools, Rust, and the MicroTeX-master and tree-sitter-master source directories. Install Qt Widgets, Svg, Network, Qml, Test and the private QtCore headers. Cargo may need network access on the first build to fetch locked dependencies.

```bash
sudo apt update
sudo apt install -y build-essential clang-18 clang-tools-18 libglvnd-dev libegl-dev libxkbcommon-x11-0 libxcb-cursor0 fonts-noto-cjk patchelf xterm
cd /mnt/c/code/vs/camelliaMd
bash tools/ubuntu.sh build
bash tools/ubuntu.sh test
bash tools/ubuntu.sh run
bash tools/ubuntu.sh package
```

The `run` step is interactive. Close the editor to continue. Override `QT_ROOT` and `DEPS` if your Qt kit and dependency sources are outside `~/Qt/6.12.1/gcc_64` and `/mnt/c/code/thirdParty`. The default is four parallel jobs, configurable with `JOBS`. Builds go to `out/ubuntu-x64`. If cross-filesystem builds are slow, run `export BUILD_DIR="$HOME/build/camelliaMd"` before building and use the same terminal for subsequent steps.

Each step logs to `out/ubuntu-<action>.log`. The test step runs core tests, diagram and math probes and a subset of offscreen editor tests. Packaging checks shared libraries and the renderer and writes `release/0.3.18/ubuntu/camelliaMd-0.3.18-ubuntu24.04-x64.tar.gz`. Before distributing, check Chinese input, saving, themes and script launching on the target desktop.
