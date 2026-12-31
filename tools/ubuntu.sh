#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
mkdir -p out
action=${1:-build}
case $action in build|test|run|package) ;; *) echo 'Usage: bash tools/ubuntu.sh [build|test|run|package]'; exit 2;; esac
exec > >(tee "$root/out/ubuntu-$action.log") 2>&1
export PATH="$HOME/.cargo/bin:$HOME/Qt/Tools/CMake/bin:$HOME/Qt/Tools/Ninja:$PATH"
qt=${QT_ROOT:-$HOME/Qt/6.12.1/gcc_64}
deps=${DEPS:-/mnt/c/code/thirdParty}
build=${BUILD_DIR:-$root/out/ubuntu-x64}
export CC=${CC:-clang-18} CXX=${CXX:-clang++-18}
case $action in
build)
    cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_PREFIX_PATH="$qt" -DDEPS="$deps" -DBUILD_TESTING=ON
    cmake --build "$build" --parallel "${JOBS:-4}"
    ;;
test)
    QT_QPA_PLATFORM=offscreen ctest --test-dir "$build" --output-on-failure -R '^(core\.|diagram\.|rendering\.|editor\.(drop030|features210|markdown029|code|breaks|navigation|projection)$)'
    ;;
run)
    exec "$build/camelliaMd"
    ;;
package)
    version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build/CMakeCache.txt")
    [[ -n $version && $(uname -m) == x86_64 ]]
    name="camelliaMd-$version-ubuntu24.04-x64"
    dest="$root/release/$version/ubuntu"
    mkdir -p "$dest"
    stage=$(mktemp -d "$build/portable-XXXXXX")
    app="$stage/$name"
    mkdir -p "$app"/{lib,plugins,licenses}
    cp -r "$build"/{camelliaMd,camelliaRender,camelliaScript,examples,res,qtbase_*.qm,camellia*.ico} "$app/"
    cp "$build/libcamellia_diagram.so" "$app/lib/"
    chmod 755 "$app"/camellia{Md,Script,Render}
    for plugin in platforms imageformats iconengines platforminputcontexts xcbglintegrations tls networkinformation; do
        if [[ -d $qt/plugins/$plugin ]]; then cp -r "$qt/plugins/$plugin" "$app/plugins/"; fi
    done
    # Resolve the actual Qt/ICU dependencies for this kit, including plugin dependencies.
    pending=("$app"/camellia{Md,Script,Render} "$app"/plugins/*/*.so)
    for ((i=0; i<${#pending[@]}; ++i)); do
        needed=$(patchelf --print-needed "${pending[i]}")
        while IFS= read -r soname; do
            case $soname in
                libQt6*.so.*|libicu*.so.*)
                    if [[ -f "$qt/lib/$soname" && ! -e "$app/lib/$soname" ]]; then
                        cp -L "$qt/lib/$soname" "$app/lib/"
                        pending+=("$app/lib/$soname")
                    fi
                    ;;
            esac
        done <<< "$needed"
    done
    for file in "$app"/lib/*.so.*; do
        patchelf --set-rpath '$ORIGIN' "$file"
    done
    for plugin in "$app"/plugins/*/*.so; do
        patchelf --set-rpath '$ORIGIN/../../lib' "$plugin"
    done
    for exe in "$app"/camellia{Md,Script,Render}; do
        patchelf --set-rpath '$ORIGIN/lib' "$exe"
    done
    printf '[Paths]\nPrefix=.\nPlugins=plugins\nLibraries=lib\n' > "$app/qt.conf"
    cp LICENSE UBUNTU.md "$app/"
    cp THIRD_PARTY_NOTICES.md "$app/licenses/"
    cp "$deps/MicroTeX-master/LICENSE" "$app/licenses/MicroTeX.txt"
    cp "$deps/tree-sitter-master/LICENSE" "$app/licenses/Tree-sitter.txt"
    cp third_party/md4c/LICENSE.md "$app/licenses/MD4C.md"
    cp /usr/share/common-licenses/{LGPL-3,GPL-3} "$app/licenses/"
    if [[ -d $qt/../../Licenses ]]; then cp -r "$qt/../../Licenses" "$app/licenses/Qt"; fi
    python3 tools/rust-notices.py "$app/licenses"
    for file in "$app"/camellia{Md,Script,Render} "$app/plugins/platforms/libqxcb.so" "$app/plugins/platforms/libqoffscreen.so"; do
        result=$(env -u LD_LIBRARY_PATH ldd "$file")
        if grep -q 'not found' <<< "$result"; then echo "$result"; exit 1; fi
    done
    QT_QPA_PLATFORM=offscreen "$app/camelliaRender" --probe
    tar --mode="u+rwX,go+rX,go-w" -czf "$stage/$name.tar.gz" -C "$stage" "$name"
    mv "$stage/$name.tar.gz" "$dest/"
    echo "$dest/$name.tar.gz"
    ;;
esac
