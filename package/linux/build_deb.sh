#!/usr/bin/env bash
# =====================================================================
# 构建 Linux deb 包。
#
# 用法：
#   build_deb.sh [-v 版本号] [-a amd64|arm64] [-s 构建输出目录] [-q Qt前缀]
#
#   -v 缺省从根 CMakeLists.txt 的 project(... VERSION ...) 提取
#   -s 缺省为当前目录（CI 里 working-directory 就是 build/Output）
#   -q 缺省读环境变量 QT_ROOT；给定时把 Qt 运行时打包进 /opt/bineasytier，
#      使 deb 不依赖发行版自带的 Qt 6.8（Ubuntu 24.04 只有 6.4）
# =====================================================================
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"

VERSION=""
ARCH="amd64"
STAGE_DIR=""
QT_PREFIX="${QT_ROOT:-}"

while [[ $# -gt 0 ]]; do
    case "$1" in
        -v|--version) VERSION="${2:-}"; shift 2 ;;
        -a|--arch)    ARCH="${2:-}"; shift 2 ;;
        -s|--stage)   STAGE_DIR="${2:-}"; shift 2 ;;
        -q|--qt-root) QT_PREFIX="${2:-}"; shift 2 ;;
        *) echo "未知参数: $1" >&2; exit 1 ;;
    esac
done

if [[ -z "$VERSION" ]]; then
    VERSION="$(grep -E '^project\(BinEasyTier VERSION ' "$REPO_ROOT/CMakeLists.txt" \
        | sed -E 's/.*VERSION ([0-9]+\.[0-9]+\.[0-9]+).*/\1/')"
fi
if [[ -z "$VERSION" ]]; then
    echo "错误: 无法确定版本号，请用 -v 指定" >&2
    exit 1
fi

case "$ARCH" in
    amd64|arm64) ;;
    *) echo "错误: 不支持的架构: $ARCH（支持 amd64 / arm64）" >&2; exit 1 ;;
esac

STAGE_DIR="${STAGE_DIR:-$(pwd)}"
STAGE_DIR="$(cd "$STAGE_DIR" && pwd)"
ASSETS_DIR="$REPO_ROOT/assets"

PACKAGE_NAME="bineasytier"
WORK_DIR="$(mktemp -d)"
BUILD_DIR="$WORK_DIR/${PACKAGE_NAME}_${ARCH}"
APP_DIR="$BUILD_DIR/opt/bineasytier"
DEB_NAME="${PACKAGE_NAME}_v${VERSION}_linux_${ARCH}.deb"

cleanup() { rm -rf "$WORK_DIR"; }
trap cleanup EXIT

echo "[INFO] 版本: $VERSION  架构: $ARCH"
echo "[INFO] 构建输出: $STAGE_DIR"
echo "[INFO] Qt 前缀: ${QT_PREFIX:-<未指定，依赖系统 Qt>}"

mkdir -p "$BUILD_DIR/DEBIAN" "$APP_DIR" \
         "$BUILD_DIR/usr/share/applications" \
         "$BUILD_DIR/usr/share/icons/hicolor/256x256/apps" \
         "$BUILD_DIR/etc/systemd/system"

echo "[INFO] 复制程序文件..."
shopt -s nullglob
for f in "$STAGE_DIR"/*; do
    [[ -f "$f" ]] || continue
    base="$(basename "$f")"
    case "$base" in
        *.a|*.lib|tst*|*.AppImage|*.deb|*.zip) echo "[INFO] 跳过: $base"; continue ;;
    esac
    cp -a "$f" "$APP_DIR/"
done
shopt -u nullglob

# 主程序改名 .bin，入口换成设置 LD_LIBRARY_PATH 的包装脚本
if [[ -f "$APP_DIR/BinEasyTier" ]]; then
    mv "$APP_DIR/BinEasyTier" "$APP_DIR/bineasytier.bin"
elif [[ -f "$APP_DIR/bineasytier" ]]; then
    mv "$APP_DIR/bineasytier" "$APP_DIR/bineasytier.bin"
fi
[[ -f "$APP_DIR/bineasytier.bin" ]] || { echo "错误: 未找到主程序" >&2; exit 1; }

cat > "$APP_DIR/bineasytier" <<'WRAPPER'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$HERE/bineasytier.bin" "$@"
WRAPPER
chmod 755 "$APP_DIR/bineasytier" "$APP_DIR/bineasytier.bin"

# 自带 Qt 运行时（库 / 插件 / QML）
if [[ -n "$QT_PREFIX" ]]; then
    bash "$SCRIPT_DIR/bundle_runtime.sh" --dir "$APP_DIR" --qt-root "$QT_PREFIX" \
        --qml-src "$REPO_ROOT/src/qml"
else
    echo "[WARN] 未指定 Qt 前缀：包将依赖系统 Qt 6.8（Ubuntu 24.04 装不上）" >&2
fi

echo "[INFO] 复制图标与控制文件..."
install -m 644 "$ASSETS_DIR/favicon/bineasytier.png" \
    "$BUILD_DIR/usr/share/icons/hicolor/256x256/apps/bineasytier.png"
install -m 644 "$ASSETS_DIR/favicon/bineasytier.png" "$APP_DIR/bineasytier.png"

sed -e "s/^Version: .*/Version: ${VERSION}/" \
    -e "s/^Architecture: .*/Architecture: ${ARCH}/" \
    "$SCRIPT_DIR/DEBIAN/control" > "$BUILD_DIR/DEBIAN/control"

install -m 755 "$SCRIPT_DIR/DEBIAN/postinst" "$BUILD_DIR/DEBIAN/postinst"
install -m 755 "$SCRIPT_DIR/DEBIAN/prerm" "$BUILD_DIR/DEBIAN/prerm"
install -m 644 "$SCRIPT_DIR/bineasytier.desktop" "$BUILD_DIR/usr/share/applications/bineasytier.desktop"
install -m 644 "$SCRIPT_DIR/bineasytier-daemon.service" "$BUILD_DIR/etc/systemd/system/bineasytier-daemon.service"

find "$APP_DIR" -type f -exec chmod 755 {} +
find "$APP_DIR" -type d -exec chmod 755 {} +

echo "[INFO] 构建 Debian 包..."
dpkg-deb --build "$BUILD_DIR" "./$DEB_NAME"
echo "[INFO] 打包完成: $(pwd)/$DEB_NAME ($(du -h "./$DEB_NAME" | cut -f1))"
