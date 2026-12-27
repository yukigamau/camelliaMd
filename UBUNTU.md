# camelliaMd · Ubuntu 24.04 x64

## 使用便携包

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

每一步的日志写入 `out/ubuntu-操作名.log`。test 运行核心测试、图表与公式探针和一组离屏编辑器测试。package 检查共享库和渲染器，生成 `release/0.2.9/ubuntu/camelliaMd-0.2.9-ubuntu24.04-x64.tar.gz`。发布前还需在目标桌面验证中文输入、文件保存、主题和脚本启动。
