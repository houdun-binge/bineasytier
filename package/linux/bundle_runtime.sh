#!/usr/bin/env bash
# =====================================================================
# 把 Qt 运行时（库 / 插件 / QML 模块）部署进 AppDir。
#
# 目的：让 deb 不再依赖发行版自带的 Qt 版本。Qt 6.8 目前只有 Debian 13 /
# Ubuntu 25.04+ 才在官方仓库里，直接写 libqt6core6 (>= 6.8) 会让包在
# Ubuntu 22.04 / 24.04、Debian 12、Deepin 23 上装不上。
#
# 用法：
#   bundle_runtime.sh --dir <AppDir> --qt-root <Qt 安装前缀> [--qml-src <QML 源码目录>]
#
# 依赖：ldd（libc-bin）、objdump（binutils）、python3、qmlimportscanner（Qt bin）
# =====================================================================
set -euo pipefail

APPDIR=""
QT_ROOT="${QT_ROOT:-}"
QML_SRC=""

usage() {
    echo "用法: $(basename "$0") --dir <AppDir> --qt-root <Qt前缀> [--qml-src <目录>]" >&2
    exit 1
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        -d|--dir)       APPDIR="${2:-}"; shift 2 ;;
        -q|--qt-root)   QT_ROOT="${2:-}"; shift 2 ;;
        -r|--qml-src)   QML_SRC="${2:-}"; shift 2 ;;
        *) usage ;;
    esac
done

[[ -n "$APPDIR" && -n "$QT_ROOT" ]] || usage
[[ -d "$APPDIR" ]] || { echo "AppDir 不存在: $APPDIR" >&2; exit 1; }
[[ -d "$QT_ROOT" ]] || { echo "Qt 前缀不存在: $QT_ROOT" >&2; exit 1; }

HERE="$(cd "$(dirname "$0")" && pwd)"
QML_SRC="${QML_SRC:-$HERE/../../src/qml}"

LIBDIR="$APPDIR/lib"
PLUGDIR="$APPDIR/plugins"
QMLDIR="$APPDIR/qml"
mkdir -p "$LIBDIR" "$PLUGDIR" "$QMLDIR"

# 按 SONAME 复制：DT_NEEDED 记的是 libQt6Core.so.6，复制文件必须叫这个名字
copy_lib_by_soname() {
    local src="$1"
    local soname
    soname="$(objdump -p "$src" 2>/dev/null | awk '/SONAME/ {print $2; exit}')"
    [[ -n "$soname" ]] || soname="$(basename "$src")"
    if [[ ! -f "$LIBDIR/$soname" ]]; then
        cp -L "$src" "$LIBDIR/$soname"
        echo "  lib/$soname"
    fi
}

# 遍历一个二进制的动态依赖；只收 Qt 前缀下的库，系统库交给 control 的 Depends
copy_qt_deps_of() {
    local bin="$1"
    local lib
    ldd "$bin" 2>/dev/null | awk '/=> \//{print $3}' | while read -r lib; do
        case "$lib" in
            "$QT_ROOT"/*) copy_lib_by_soname "$lib" ;;
        esac
    done
}

echo "[bundle] 复制 Qt 库..."
# Qt 库之间互相依赖，迭代到不再新增为止
for _ in 1 2 3 4 5; do
    before="$(find "$LIBDIR" -maxdepth 1 -type f | wc -l)"
    for f in "$APPDIR/bineasytier.bin" "$APPDIR/bineasytier-daemon" "$LIBDIR"/*.so*; do
        [[ -e "$f" ]] || continue
        copy_qt_deps_of "$f" >/dev/null
    done
    after="$(find "$LIBDIR" -maxdepth 1 -type f | wc -l)"
    [[ "$before" == "$after" ]] && break
done

echo "[bundle] 复制 Qt 插件..."
for d in platforms platforminputcontexts platformthemes imageformats iconengines tls \
         networkinformation xcbglintegrations egldeviceintegrations generic sqldrivers \
         wayland-shell-integration wayland-decoration-client wayland-graphics-integration-client; do
    if [[ -d "$QT_ROOT/plugins/$d" ]]; then
        mkdir -p "$PLUGDIR"
        cp -a "$QT_ROOT/plugins/$d" "$PLUGDIR/" 2>/dev/null || true
    fi
done
# 插件自身也会链 Qt 库（例如 xcb 插件链 Qt6XcbQpa），把它们的依赖也收进来
for _ in 1 2 3; do
    before="$(find "$LIBDIR" -maxdepth 1 -type f | wc -l)"
    find "$PLUGDIR" -type f -name '*.so' -print0 | while IFS= read -r -d "" so; do
        copy_qt_deps_of "$so" >/dev/null
    done
    after="$(find "$LIBDIR" -maxdepth 1 -type f | wc -l)"
    [[ "$before" == "$after" ]] && break
done

echo "[bundle] 复制 QML 模块..."
# 直接按清单复制：qmlimportscanner 在 aqt 的部分发行包里不可用（CI 里就缺），
# 而 QtQuick 目录已经把 QtQuick.Controls / Layouts / Templates / Window / Dialogs /
# Effects / Shapes 全部包含在内，一份清单即可覆盖本应用的全部 import。
copy_qml_module() {
    local rel="$1"
    local src="$QT_ROOT/qml/$rel"
    local dst="$QMLDIR/$rel"
    [[ -d "$src" ]] || return 0
    [[ -d "$dst" ]] && return 0
    mkdir -p "$(dirname "$dst")"
    cp -a "$src" "$dst"
    echo "  qml/$rel"
}
for m in QtQuick QtQml Qt QtCore QtNetwork QtQuick3D; do
    copy_qml_module "$m"
done

# QtQuick 之外若还有扫描结果（例如未来引入 QtQuick.VirtualKeyboard），一并补上
SCANNER="$QT_ROOT/bin/qmlimportscanner"
if [[ -x "$SCANNER" && -d "$QML_SRC" ]]; then
    "$SCANNER" -rootPath "$QML_SRC" -importPath "$QT_ROOT/qml" > "$APPDIR/qml-imports.json" 2>/dev/null || true
    python3 - "$APPDIR/qml-imports.json" "$QT_ROOT/qml" "$QMLDIR" <<'PY'
import json, os, shutil, sys
manifest, qml_root, dest_root = sys.argv[1], sys.argv[2], sys.argv[3]
try:
    with open(manifest, encoding="utf-8") as fh:
        data = json.load(fh)
except Exception:
    data = []
copied = 0
for item in data:
    path = item.get("path") or ""
    if not path.startswith(qml_root):
        continue
    rel = os.path.relpath(path, qml_root)
    if rel.startswith(".."):
        continue
    target = os.path.join(dest_root, rel)
    if os.path.isdir(target):
        continue
    os.makedirs(os.path.dirname(target), exist_ok=True)
    shutil.copytree(path, target)
    copied += 1
print(f"  qml 额外模块 {copied} 个")
PY
fi

# QML 模块里的插件（libqtquickcontrols2plugin.so 等）也是 ElF 共享库，
# 它们依赖的 Qt 库必须一并收进 lib/，否则运行期 dlopen 报 cannot open shared object
echo "[bundle] 补齐 QML 插件的 Qt 依赖..."
for _ in 1 2 3 4; do
    before="$(find "$LIBDIR" -maxdepth 1 -type f | wc -l)"
    find "$QMLDIR" -type f -name '*.so' -print0 | while IFS= read -r -d "" so; do
        copy_qt_deps_of "$so" >/dev/null
    done
    after="$(find "$LIBDIR" -maxdepth 1 -type f | wc -l)"
    [[ "$before" == "$after" ]] && break
done

cat > "$APPDIR/qt.conf" <<'EOF'
[Paths]
Prefix = .
Libraries = lib
Plugins = plugins
QmlImports = qml
EOF

# 记录部署结果，CI 日志里能直接看到体积
du -sh "$LIBDIR" "$PLUGDIR" "$QMLDIR" || true
echo "[bundle] 完成"
