#!/usr/bin/env bash
# 编译 BinEasyTier Windows 安装包（NSIS 3 / MUI2）
#
# 用法：
#   ./build_installer.sh              # 使用默认版本 1.1.0
#   ./build_installer.sh 1.2.6        # 指定版本号
#
# 可选环境变量：
#   SRC_DIR   待打包的目录（默认 <workspace>/stage-ui，需已 windeployqt）
#   OUT_DIR   安装包输出目录（默认 <workspace>/dist）
#   NSIS_BIN  makensis 所在目录（默认 <workspace>/build-env/msys64/ucrt64/bin）
#
# 依赖：makensis（MSYS2: pacman -S mingw-w64-ucrt-x86_64-nsis）
set -euo pipefail

SH_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SH_DIR/../.." && pwd)"
WS_ROOT="$(cd "$REPO_ROOT/.." && pwd)"

VERSION="${1:-1.2.6}"
SRC_DIR="${SRC_DIR:-$WS_ROOT/stage-ui}"
OUT_DIR="${OUT_DIR:-$WS_ROOT/dist}"
NSIS_BIN="${NSIS_BIN:-$WS_ROOT/build-env/msys64/ucrt64/bin}"

# makensis 不在 PATH 时，尝试从构建环境补齐
if ! command -v makensis >/dev/null 2>&1; then
  if [ -x "$NSIS_BIN/makensis.exe" ]; then
    export PATH="$NSIS_BIN:$PATH"
  else
    echo "错误：未找到 makensis。请安装 NSIS 或设置 NSIS_BIN。" >&2
    exit 1
  fi
fi

if [ ! -d "$SRC_DIR" ]; then
  echo "错误：待打包目录不存在：$SRC_DIR" >&2
  exit 1
fi
if [ ! -f "$SRC_DIR/BinEasyTier.exe" ]; then
  echo "错误：$SRC_DIR 中缺少 BinEasyTier.exe，请先完成 windeployqt 部署。" >&2
  exit 1
fi

mkdir -p "$OUT_DIR"

# MSYS2 会把 /D 之类参数误当路径做转换，必须关闭
export MSYS2_ARG_CONV_EXCL="*"

to_win() { cygpath -w "$1" 2>/dev/null || printf '%s' "$1"; }
SRC_WIN="$(to_win "$SRC_DIR")"
OUT_WIN="$(to_win "$OUT_DIR")"

echo "版本      : $VERSION"
echo "打包源目录: $SRC_WIN"
echo "输出目录  : $OUT_WIN"
echo "文件数量  : $(find "$SRC_DIR" -type f | wc -l)"
echo "目录体积  : $(du -sh "$SRC_DIR" | cut -f1)"
echo

cd "$SH_DIR"
makensis -V2 \
  -DAPP_VERSION="$VERSION" \
  -DSRC_DIR="$SRC_WIN" \
  -DOUT_DIR="$OUT_WIN" \
  package.nsi

OUT_FILE="$OUT_DIR/bineasytier_v${VERSION}_windows_amd64_setup.exe"
if [ -f "$OUT_FILE" ]; then
  echo
  echo "生成成功：$OUT_FILE"
  echo "体积     ：$(du -h "$OUT_FILE" | cut -f1)"
else
  echo "编译结束但未找到输出文件：$OUT_FILE" >&2
  exit 1
fi
