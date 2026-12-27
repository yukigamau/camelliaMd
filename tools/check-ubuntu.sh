#!/usr/bin/env bash
# Run inside Ubuntu. No sudo, downloads or changes to the installed toolchain.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$root/out"
exec > >(tee "$root/out/ubuntu-check.log") 2>&1
trap 'echo "检查未完成，失败行号 $LINENO"' ERR
source /etc/os-release
echo "$PRETTY_NAME / $(uname -m) / DISPLAY=${DISPLAY:-unset} / WAYLAND_DISPLAY=${WAYLAND_DISPLAY:-unset}"
export PATH="$HOME/.cargo/bin:$HOME/Qt/Tools/CMake/bin:$HOME/Qt/Tools/Ninja:$PATH"
export CC=${CC:-clang-18} CXX=${CXX:-clang++-18}
missing=0
for tool in "$CC" "$CXX" cmake ninja cargo rustc; do
	if command -v "$tool"; then "$tool" --version | head -1; else echo "缺少 $tool"; missing=1; fi
done
qt=${QT_ROOT:-$(find "$HOME/Qt" /opt/Qt -path '*/gcc_64/lib/cmake/Qt6/Qt6Config.cmake' -print 2>/dev/null | sort -V | tail -1)}
qt=${qt%/lib/cmake/Qt6/Qt6Config.cmake}
echo "Qt: ${qt:-未找到，请指定 QT_ROOT}"
if [[ -z "$qt" ]]; then missing=1; fi
deps=${DEPS:-/mnt/c/code/thirdParty}
for f in MicroTeX-master/src/platform/qt/graphic_qt.cpp tree-sitter-master/lib/src/lib.c; do
	if [[ ! -r "$deps/$f" ]]; then echo "缺少 $deps/$f";missing=1;fi
done
if [[ $missing != 0 ]]; then exit 1; fi
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cat > "$tmp/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.28)
project(probe LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 23)
find_package(Qt6 6.6 REQUIRED COMPONENTS Widgets Network Svg Qml Test)
message(STATUS "Linux Qt ${Qt6_VERSION} at ${Qt6_DIR}")
get_target_property(includes Qt6::Core INTERFACE_INCLUDE_DIRECTORIES)
find_path(zip QtCore/private/qzipwriter_p.h PATHS ${includes} PATH_SUFFIXES ${Qt6Core_VERSION} REQUIRED)
add_executable(probe main.cpp)
target_sources(probe PRIVATE FILE_SET CXX_MODULES FILES check.cppm)
target_include_directories(probe PRIVATE ${zip})
target_link_libraries(probe PRIVATE Qt6::Widgets Qt6::Network Qt6::Svg Qt6::Qml Qt6::Test)
EOF
echo 'export module check; export int answer() { return 42; }' > "$tmp/check.cppm"
cat > "$tmp/main.cpp" <<'EOF'
#include <QApplication>
#include <QBuffer>
#include <QJSEngine>
#include <QSvgRenderer>
#include <QtCore/private/qzipwriter_p.h>
import check;
int main(int argc, char **argv)
{
	QApplication app(argc,argv);
	QJSEngine js;
	QSvgRenderer svg;
	QByteArray bytes;
	QBuffer buffer(&bytes);
	buffer.open(QIODevice::WriteOnly);
	QZipWriter zip(&buffer);
	zip.addFile("check", QByteArray("OK"));
	zip.close();
	return bytes.startsWith("PK") && js.evaluate("6*7").toInt()==answer() ? 0 : 1;
}
EOF
cmake -S "$tmp" -B "$tmp/build" -G Ninja -DCMAKE_PREFIX_PATH="$qt"
cmake --build "$tmp/build" -j 4
QT_QPA_PLATFORM=offscreen "$tmp/build/probe"
if [[ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]]; then
	"$tmp/build/probe"
else
	echo "未检测到图形会话，WSLg 尚未验证"
fi
echo "Qt 和 C++ 模块检查通过，检查 Mermaid 离线构建"
cargo build --locked --offline --manifest-path "$root/bridge/Cargo.toml" --target-dir "$tmp/cargo" -j 4
echo "环境探测通过。此检查不代表 camelliaMd 已完成 Linux 移植。"
