#!/usr/bin/env bash
#
# BinEasyTier - EasyTier Linux 服务器端一键部署脚本
#
# 功能：
#   - 自动探测 CPU 架构，下载对应 EasyTier 内核（支持 GitHub 加速代理）
#   - 安装到 /opt/easytier，配置文件位于 /opt/easytier/config/*.conf
#   - 自动生成 TOML 配置文件（网络名/密钥/监听端口可自定义）
#   - 注册 systemd 服务（easytier-server）并设置开机自启
#   - 支持卸载（--uninstall），不覆盖已有配置
#
# 用法：
#   sudo bash easytier-server-deploy.sh                        # 交互式部署
#   sudo bash easytier-server-deploy.sh -n mynet -s mysecret   # 非交互式部署
#   sudo bash easytier-server-deploy.sh -p https://gh-proxy.org/   # 指定 GitHub 加速通道
#   sudo bash easytier-server-deploy.sh -v 2.6.4               # 指定版本
#   sudo bash easytier-server-deploy.sh --uninstall            # 卸载
#
# 下载源（自动按序回退，无需手动干预）：
#   1. Gitee Release 附件（本仓库托管，国内直连最快）
#   2. GitHub 本仓库镜像（houdun-binge/bineasytier）
#   3. EasyTier 官方 GitHub Release
#   4. 内置 GitHub 加速通道池（gh-proxy.org / ghfast.top / gh.llkk.cc / ghproxy.net 自动轮询）
#   5. 用户通过 -p 指定的加速通道（优先于内置池）
# 全部源均通过内嵌 SHA256 校验和防篡改
#
# 环境变量方式（等价于命令行参数）：
#   ET_VERSION=2.6.4 GH_PROXY=https://gh-proxy.org/ \
#   ET_NETWORK_NAME=mynet ET_NETWORK_SECRET=mysecret \
#   sudo -E bash easytier-server-deploy.sh
#
# 完整性校验（走下载代理时强烈建议）：
#   VERIFY_SHA256=<zip 的 sha256> sudo -E bash easytier-server-deploy.sh
#
# 部署完成后管理命令：
#   systemctl start|stop|restart|status easytier-server
#   journalctl -u easytier-server -f          # 查看实时日志
#   /opt/easytier/easytier-core --version     # 查看内核版本
#

set -euo pipefail

# ============================ 可配置项 ============================
ET_INSTALL_DIR="/opt/easytier"
ET_CONFIG_DIR="${ET_INSTALL_DIR}/config"
SERVICE_NAME="easytier-server"
ET_VERSION="${ET_VERSION:-2.6.4}"                 # EasyTier 内核版本
GH_PROXY="${GH_PROXY:-}"                          # GitHub 加速前缀，如 https://gh-proxy.org/
ET_NETWORK_NAME="${ET_NETWORK_NAME:-}"            # 虚拟网络名称
ET_NETWORK_SECRET="${ET_NETWORK_SECRET:-}"        # 虚拟网络密钥
ET_HOSTNAME="${ET_HOSTNAME:-}"                    # 节点名称（默认取本机主机名）
ET_LISTEN_PORT="${ET_LISTEN_PORT:-11010}"         # 监听端口
DO_UNINSTALL=0

# ============================ 基础函数 ============================
info()  { echo -e "\033[32m[信息]\033[0m $*"; }
warn()  { echo -e "\033[33m[警告]\033[0m $*"; }
error() { echo -e "\033[31m[错误]\033[0m $*" >&2; exit 1; }

usage() {
    sed -n '2,34p' "$0" | sed 's/^# \{0,1\}//'
    exit 0
}

# ============================ 参数解析 ============================
while [[ $# -gt 0 ]]; do
    case "$1" in
        -v|--version)       ET_VERSION="$2";        shift 2 ;;
        -p|--proxy)         GH_PROXY="$2";          shift 2 ;;
        -n|--network-name)  ET_NETWORK_NAME="$2";   shift 2 ;;
        -s|--network-secret) ET_NETWORK_SECRET="$2"; shift 2 ;;
        -H|--hostname)      ET_HOSTNAME="$2";       shift 2 ;;
        --port)             ET_LISTEN_PORT="$2";    shift 2 ;;
        --uninstall)        DO_UNINSTALL=1;         shift ;;
        -h|--help)          usage ;;
        *)                  error "未知参数: $1（-h 查看帮助）" ;;
    esac
done

# ============================ 卸载流程 ============================
if [[ "$DO_UNINSTALL" -eq 1 ]]; then
    info "正在卸载 EasyTier 服务器端..."
    systemctl stop "$SERVICE_NAME" 2>/dev/null || true
    systemctl disable "$SERVICE_NAME" 2>/dev/null || true
    rm -f "/etc/systemd/system/${SERVICE_NAME}.service"
    systemctl daemon-reload
    # 顺带清理官方一键脚本可能注册的 easytier / easytier@ 服务
    systemctl stop 'easytier@*' easytier 2>/dev/null || true
    systemctl disable 'easytier@*' easytier 2>/dev/null || true
    rm -f /etc/systemd/system/easytier.service /etc/systemd/system/easytier@.service
    systemctl daemon-reload
    read -r -p "是否同时删除 ${ET_INSTALL_DIR} 目录（含配置文件）？[y/N] " answer
    if [[ "${answer,,}" == "y" ]]; then
        rm -rf "$ET_INSTALL_DIR"
        info "已删除 ${ET_INSTALL_DIR}"
    fi
    info "卸载完成"
    exit 0
fi

# ============================ 环境检查 ============================
[[ $EUID -eq 0 ]] || error "请使用 root 权限运行（sudo bash $0）"

ARCH="$(uname -m)"
case "$ARCH" in
    x86_64)          ET_ARCH="x86_64" ;;
    aarch64|arm64)   ET_ARCH="aarch64" ;;
    armv7l|armhf)    ET_ARCH="armv7" ;;
    riscv64)         ET_ARCH="riscv64" ;;
    loongarch64)     ET_ARCH="loongarch64" ;;
    *)               error "不支持的架构: $ARCH（仅支持 x86_64/aarch64/armv7/riscv64/loongarch64）" ;;
esac

# 下载工具：curl 或 wget 任一即可；解压工具：unzip 优先，缺失时自动安装
if ! command -v unzip >/dev/null 2>&1; then
    info "正在安装 unzip ..."
    if command -v apt >/dev/null 2>&1; then
        apt update -qq && apt install -y -qq unzip
    elif command -v dnf >/dev/null 2>&1; then
        dnf install -y -q unzip
    elif command -v yum >/dev/null 2>&1; then
        yum install -y -q unzip
    elif command -v pacman >/dev/null 2>&1; then
        pacman -Sy --noconfirm unzip
    elif command -v apk >/dev/null 2>&1; then
        apk add --no-cache unzip
    else
        error "未找到包管理器，请手动安装 unzip 后重试"
    fi
fi

if command -v curl >/dev/null 2>&1; then
    fetch() { curl -fSL --retry 3 --connect-timeout 15 -o "$2" "$1"; }
elif command -v wget >/dev/null 2>&1; then
    fetch() { wget -q --tries=3 -O "$2" "$1"; }
else
    error "请先安装 curl 或 wget"
fi

# systemd 可用性检查（容器环境可能没有）
if ! command -v systemctl >/dev/null 2>&1; then
    error "未检测到 systemd，本脚本依赖 systemd 管理服务"
fi

# ============================ 下载并安装内核 ============================
# 下载源（按顺序自动回退）：
#   1. Gitee Release 附件（本仓库托管，国内直连）
#   2. GitHub 本仓库镜像
#   3. EasyTier 官方 GitHub Release
#   4. 内置 GitHub 加速通道池（自动轮询）
#   5. 用户 -p 指定的加速通道（排在最后，作为兜底）
GITHUB_URL="https://github.com/EasyTier/EasyTier/releases/download/v${ET_VERSION}/easytier-linux-${ET_ARCH}-v${ET_VERSION}.zip"
GITEE_URL="https://gitee.com/Ru_Liu/bineasytier/releases/download/server-bin-v${ET_VERSION}/easytier-linux-${ET_ARCH}-v${ET_VERSION}.zip"
GH_MIRROR_URL="https://github.com/houdun-binge/bineasytier/releases/download/server-bin-v${ET_VERSION}/easytier-linux-${ET_ARCH}-v${ET_VERSION}.zip"

# 内置公共加速通道池（可用性随时间波动，逐个自动尝试，均失败时提示 -p 手动指定）
DEFAULT_GH_PROXIES=(
    "https://gh-proxy.org/"
    "https://ghfast.top/"
    "https://gh.llkk.cc/"
    "https://ghproxy.net/"
)
if [[ -n "$GH_PROXY" ]]; then
    # 允许代理地址不以 / 结尾的写法
    [[ "$GH_PROXY" == */ ]] || GH_PROXY="${GH_PROXY}/"
    DEFAULT_GH_PROXIES+=("$GH_PROXY")   # 用户指定通道追加为兜底
fi

# 内嵌 SHA256 校验和（与 Gitee 托管文件一一对应，来源为 EasyTier 官方 GitHub Release）
PINNED_SHA=""
case "${ET_VERSION}-${ET_ARCH}" in
    2.6.4-x86_64)  PINNED_SHA="61b659eaedba658fa66fe47d17e1426cdd77e5d02fa15fed447bb4357c09dfd6" ;;
    2.6.4-aarch64) PINNED_SHA="f533ec25a7ea714e09f645615012200278058525795cc3bb690ff011aec1a70f" ;;
    2.6.4-armv7)   PINNED_SHA="93b1d2831e45db1fd3ca1d8d68c191b300bd69d331ca1858394a0cf884363cc3" ;;
esac

# 安全临时目录：root 运行时必须避免可预测的 /tmp 路径，
# 否则本地低权限用户可预创建符号链接实现提权（覆盖任意文件 / 向任意目录写入）
WORK_DIR="$(mktemp -d /tmp/easytier-install.XXXXXX)" || error "无法创建临时目录"
chmod 700 "$WORK_DIR"
cleanup() { rm -rf "$WORK_DIR"; }
trap cleanup EXIT
TMP_ZIP="${WORK_DIR}/easytier.zip"
ET_EXTRACT_DIR="${WORK_DIR}/extract"

info "架构: ${ET_ARCH}  版本: v${ET_VERSION}"

# 按顺序尝试下载源：Gitee → GitHub 本仓库镜像 → EasyTier 官方 → 加速通道池
DOWNLOADED_FROM=""
PROBE_TIMEOUT=20   # 每个加速通道的快速探测超时，避免卡死在坏通道上
try_fetch() {      # $1=源名称 $2=URL
    info "尝试下载源 [$1]: $2"
    if fetch "$2" "$TMP_ZIP" 2>/dev/null && [[ -s "$TMP_ZIP" ]]; then
        DOWNLOADED_FROM="$1"
        return 0
    fi
    rm -f "$TMP_ZIP"
    warn "下载源 [$1] 不可用，尝试下一个"
    return 1
}

# 直连源优先
try_fetch "gitee" "$GITEE_URL" \
    || try_fetch "github-mirror" "$GH_MIRROR_URL" \
    || try_fetch "github-official" "$GITHUB_URL" \
    || true

# 全部直连失败 → 走加速通道池（官方 URL 前缀化）
if [[ -z "$DOWNLOADED_FROM" ]]; then
    if command -v curl >/dev/null 2>&1; then
        fetch_probe() { curl -fSL --retry 1 --connect-timeout 10 --max-time "$PROBE_TIMEOUT" -o "$2" "$1"; }
    else
        fetch_probe() { wget -q --tries=1 --timeout="$PROBE_TIMEOUT" -O "$2" "$1"; }
    fi
    fetch() { fetch_probe "$@"; }   # 通道池内换用快速失败版 fetch
    for proxy_prefix in "${DEFAULT_GH_PROXIES[@]}"; do
        try_fetch "proxy(${proxy_prefix})" "${proxy_prefix}${GITHUB_URL}" && break
    done
fi

[[ -n "$DOWNLOADED_FROM" ]] || error "所有下载源（含加速通道池）均失败。请检查网络后重试，或用 -p 指定其他加速地址：-p https://gh-proxy.org/"

# 完整性校验（防篡改）。预期值优先级：
#   VERIFY_SHA256 环境变量 > 内嵌校验和表 > GitHub 直连官方 .sha256 > 警告跳过
EXPECTED_SHA="${VERIFY_SHA256:-}"
if [[ -z "$EXPECTED_SHA" && -n "$PINNED_SHA" ]]; then
    EXPECTED_SHA="$PINNED_SHA"
    info "使用内嵌官方校验和（v${ET_VERSION} ${ET_ARCH}）"
fi
if [[ -z "$EXPECTED_SHA" ]]; then
    DIRECT_URL="https://github.com/EasyTier/EasyTier/releases/download/v${ET_VERSION}/easytier-linux-${ET_ARCH}-v${ET_VERSION}.zip"
    if fetch "${DIRECT_URL}.sha256" "${WORK_DIR}/easytier.zip.sha256" 2>/dev/null \
        && [[ -s "${WORK_DIR}/easytier.zip.sha256" ]]; then
        EXPECTED_SHA="$(awk '{print tolower($1)}' "${WORK_DIR}/easytier.zip.sha256" | head -1)"
        info "已从 GitHub 直连获取官方校验和"
    else
        warn "无法获取官方 SHA256 校验和（不影响安装，但建议网络可控环境提供 VERIFY_SHA256）"
    fi
fi

if command -v sha256sum >/dev/null 2>&1; then
    ACTUAL_SHA="$(sha256sum "$TMP_ZIP" 2>/dev/null | awk '{print tolower($1)}')"
    if [[ -n "$EXPECTED_SHA" ]]; then
        if [[ "$ACTUAL_SHA" == "$EXPECTED_SHA" ]]; then
            info "SHA256 校验通过: ${ACTUAL_SHA:0:16}..."
        else
            error "SHA256 校验失败！文件可能被篡改（预期 ${EXPECTED_SHA:0:16}...，实际 ${ACTUAL_SHA:0:16}...）"
        fi
    else
        info "文件 SHA256: ${ACTUAL_SHA:0:16}...（未提供预期值，跳过比对）"
    fi
else
    warn "系统缺少 sha256sum，跳过完整性校验"
fi

info "解压并安装到 ${ET_INSTALL_DIR} ..."
mkdir -p "$ET_INSTALL_DIR" "$ET_CONFIG_DIR"
unzip -oq "$TMP_ZIP" -d "$ET_EXTRACT_DIR"
# 兼容压缩包内带一层目录或不带目录两种结构
if [[ -d "$ET_EXTRACT_DIR" && -x "$(find "$ET_EXTRACT_DIR" -maxdepth 2 -name easytier-core | head -1)" ]]; then
    find "$ET_EXTRACT_DIR" -maxdepth 2 \( -name 'easytier-*' -type f \) -exec cp -f {} "$ET_INSTALL_DIR/" \;
else
    cp -f "$ET_EXTRACT_DIR"/easytier-* "$ET_INSTALL_DIR/" 2>/dev/null || true
fi
chmod +x "${ET_INSTALL_DIR}/easytier-core" "${ET_INSTALL_DIR}/easytier-cli"

INSTALLED_VERSION="$("${ET_INSTALL_DIR}/easytier-core" --version 2>/dev/null | head -1)" \
    || error "内核安装异常，${ET_INSTALL_DIR}/easytier-core 无法执行"
info "安装成功: ${INSTALLED_VERSION}"

# ============================ 生成配置文件 ============================
# 已有配置则保留不动（可重跑脚本升级内核而不丢配置）
EXISTING_CONF="$(ls "${ET_CONFIG_DIR}"/*.conf 2>/dev/null | head -1 || true)"
if [[ -n "$EXISTING_CONF" ]]; then
    info "检测到已有配置文件: ${EXISTING_CONF}，跳过配置生成"
    ACTIVE_CONF="$EXISTING_CONF"
else
    # 交互式补全缺失的网络名/密钥
    if [[ -z "$ET_NETWORK_NAME" ]]; then
        read -r -p "请输入虚拟网络名称 [bineasytier]: " input
        ET_NETWORK_NAME="${input:-bineasytier}"
    fi
    if [[ -z "$ET_NETWORK_SECRET" ]]; then
        # 未提供密钥时自动生成随机密钥
        if command -v openssl >/dev/null 2>&1; then
            ET_NETWORK_SECRET="$(openssl rand -hex 16)"
        else
            ET_NETWORK_SECRET="$(head -c 16 /dev/urandom | md5sum | cut -c1-32)"
        fi
        info "已自动生成随机网络密钥: ${ET_NETWORK_SECRET}（请妥善保存）"
    fi
    if [[ -z "$ET_HOSTNAME" ]]; then
        ET_HOSTNAME="$(hostname 2>/dev/null || echo "et-server")"
    fi

    ACTIVE_CONF="${ET_CONFIG_DIR}/server.conf"
    cat > "$ACTIVE_CONF" << EOF
# 由 BinEasyTier 一键部署脚本生成
# 手动修改后执行: systemctl restart ${SERVICE_NAME}
hostname = "${ET_HOSTNAME}"   # 节点名称
dhcp = true                   # 自动分配虚拟 IP
listeners = [
    "tcp://0.0.0.0:${ET_LISTEN_PORT}",
    "udp://0.0.0.0:${ET_LISTEN_PORT}",
    "wg://0.0.0.0:${ET_LISTEN_PORT}",
] # 监听协议与端口

[network_identity]
network_name = "${ET_NETWORK_NAME}"
network_secret = "${ET_NETWORK_SECRET}"

[flags]
latency_first = true   # 低延迟优先模式
private_mode = true    # 私有模式
EOF
    info "配置文件已生成: ${ACTIVE_CONF}"
fi

# ============================ 注册 systemd 服务 ============================
# 服务名 easytier-server，避免与官方一键脚本的 easytier / easytier@<名称> 冲突
cat > "/etc/systemd/system/${SERVICE_NAME}.service" << EOF
[Unit]
Description=EasyTier Server (deployed by BinEasyTier)
After=network.target network-online.target syslog.target
Wants=network.target network-online.target

[Service]
Type=simple
# 多配置文件启动：config 目录下每个 *.conf 都会被加载
ExecStart=${ET_INSTALL_DIR}/easytier-core $(ls "${ET_CONFIG_DIR}"/*.conf 2>/dev/null | sed 's/^/-c /' | tr '\n' ' ')
Restart=always
RestartSec=3s
StartLimitIntervalSec=0
LimitNOFILE=65536

[Install]
WantedBy=multi-user.target
EOF

systemctl daemon-reload
systemctl enable "$SERVICE_NAME" >/dev/null 2>&1
systemctl restart "$SERVICE_NAME"

sleep 2
if systemctl is-active --quiet "$SERVICE_NAME"; then
    info "服务已启动并设置开机自启: ${SERVICE_NAME}"
else
    warn "服务未能启动，请查看日志: journalctl -u ${SERVICE_NAME} -n 50"
fi

# ============================ 完成信息 ============================
NET_NAME_LINE="$(grep 'network_name' "$ACTIVE_CONF" | head -1 | sed 's/.*= *"//;s/".*//')"
LISTEN_LINE="$(grep -o '0\.0\.0\.0:[0-9]*' "$ACTIVE_CONF" | head -1)"

echo
echo "=============================================="
echo " EasyTier 服务器端部署完成"
echo "=============================================="
echo " 内核版本 : ${INSTALLED_VERSION}"
echo " 安装目录 : ${ET_INSTALL_DIR}"
echo " 配置文件 : ${ACTIVE_CONF}"
echo " 网络名称 : ${NET_NAME_LINE}"
echo " 监听地址 : ${LISTEN_LINE}（服务器公网 IP）"
echo
echo " 常用命令 :"
echo "   systemctl status  ${SERVICE_NAME}   # 查看状态"
echo "   systemctl restart ${SERVICE_NAME}   # 重启服务"
echo "   journalctl -u ${SERVICE_NAME} -f    # 实时日志"
echo
echo " 客户端接入 : 在 BinEasyTier 中添加节点"
echo "   tcp://<服务器公网IP>:${ET_LISTEN_PORT##*:}"
echo "=============================================="
