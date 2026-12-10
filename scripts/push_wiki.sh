#!/usr/bin/env bash
#
# 把 docs/wiki/*.md 同步推送到 Gitee 与 GitHub 的仓库 Wiki。
#
# 前提：两端的 Wiki 仓库（<repo>.wiki.git）都必须在网页端**首次创建过一次**
#       （Gitee API 直接拒绝 `.wiki` 结尾的仓库名；GitHub 需在 Wiki 页保存
#       一次任意内容完成初始化）。创建后本脚本即可反复使用，把 docs/wiki/
#       下的页面全量同步过去。
#
# 用法：
#   bash scripts/push_wiki.sh                      # 用 git credential 里存的令牌
#   GITEE_TOKEN=xxxx GH_TOKEN=yyyy bash scripts/push_wiki.sh
#   WIKI_TARGETS=gitee bash scripts/push_wiki.sh   # 只推一端（默认 "gitee github"）
#   PRUNE=1 bash scripts/push_wiki.sh              # 删除远端多余页面（_ 开头的模板页除外）
#   GIT_HTTP_PROXY=http://127.0.0.1:7890 bash ...  # git 走代理（github.com 直连不通时）
#
# 首次创建入口：
#   Gitee:  https://gitee.com/Ru_Liu/bineasytier/wikis   → 点「创建」
#   GitHub: https://github.com/houdun-binge/bineasytier/wiki → 写任意 Home 并保存
#
set -euo pipefail

GITEE_OWNER="${GITEE_OWNER:-Ru_Liu}"
GITEE_REPO="${GITEE_REPO:-bineasytier}"
GITHUB_OWNER="${GITHUB_OWNER:-houdun-binge}"
GITHUB_REPO="${GITHUB_REPO:-bineasytier}"
BRANCH="${WIKI_BRANCH:-master}"
TARGETS="${WIKI_TARGETS:-gitee github}"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WIKI_SRC="${SCRIPT_DIR}/../docs/wiki"

if [[ ! -d "$WIKI_SRC" ]]; then
    echo "找不到 wiki 源目录: $WIKI_SRC" >&2
    exit 1
fi

# 统一提交身份（与主仓库历史归一后的身份一致）
GIT_NAME="${GIT_AUTHOR_NAME:-Ru_Liu}"
GIT_EMAIL="${GIT_AUTHOR_EMAIL:-71326157+houdun-binge@users.noreply.github.com}"

get_gitee_token() {
    if [[ -n "${GITEE_TOKEN:-}" ]]; then
        printf '%s' "$GITEE_TOKEN"
        return 0
    fi
    local creds
    creds="$(printf 'protocol=https\nhost=gitee.com\n\n' | git credential fill 2>/dev/null || true)"
    printf '%s' "$creds" | sed -n 's/^password=//p'
}

get_github_token() {
    if [[ -n "${GH_TOKEN:-}" ]]; then
        printf '%s' "$GH_TOKEN"
        return 0
    fi
    local creds
    creds="$(printf 'protocol=https\nhost=github.com\n\n' | git credential fill 2>/dev/null || true)"
    printf '%s' "$creds" | sed -n 's/^password=//p'
}

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

# 同步单个远端 wiki。参数：名称 认证URL 展示URL 初始化指引
sync_one() {
    local name="$1" auth_url="$2" show_url="$3" hint="$4"
    echo ""
    echo "===== [$name] ====="

    if ! git clone --depth 1 "$auth_url" "$TMP_DIR/wiki-$name" 2>/dev/null; then
        cat >&2 <<EOF

[$name] wiki 仓库不可用：${show_url}

${hint}

EOF
        return 1
    fi

    echo "-- 同步页面"
    cp -f "$WIKI_SRC"/*.md "$TMP_DIR/wiki-$name/"
    # GitHub wiki 的入口页固定是 Home，把首页内容镜像过去
    if [[ "$name" == "github" && -f "$WIKI_SRC/首页.md" ]]; then
        cp -f "$WIKI_SRC/首页.md" "$TMP_DIR/wiki-$name/Home.md"
    fi

    # PRUNE=1 时删除远端存在、但源目录里已没有的页面（下划线开头的
    # _Sidebar / _Footer 之类模板文件保留）。默认不删，避免误删网页端手写的页。
    if [[ "${PRUNE:-0}" == "1" ]]; then
        echo "-- 清理远端多余页面"
        for f in "$TMP_DIR/wiki-$name"/*.md; do
            base="$(basename "$f")"
            case "$base" in
                _*) continue ;;
                Home.md) continue ;;   # GitHub wiki 的入口页对应源里的 首页.md，不删
            esac
            [[ -f "$WIKI_SRC/$base" ]] || { echo "   - 删除 $base"; rm -f "$f"; }
        done
    fi

    cd "$TMP_DIR/wiki-$name"
    git add -A
    if git diff --cached --quiet; then
        echo "-- 内容无变化，跳过提交"
        return 0
    fi

    local changed
    changed="$(git diff --cached --name-only | tr '\n' ' ')"
    git -c user.name="$GIT_NAME" -c user.email="$GIT_EMAIL" \
        commit -q -m "docs(wiki): 同步 wiki 页面

${changed}"

    echo "-- 推送"
    git push -q origin "HEAD:${BRANCH}"
    echo "[$name] 完成"
}

FAIL=0

for t in $TARGETS; do
    case "$t" in
        gitee)
            TOKEN="$(get_gitee_token)"
            if [[ -z "$TOKEN" ]]; then
                echo "拿不到 Gitee 令牌。设置 GITEE_TOKEN=... 或先执行一次 git push 让 credential 记住。" >&2
                FAIL=1
                continue
            fi
            sync_one "gitee" \
                "https://oauth2:${TOKEN}@gitee.com/${GITEE_OWNER}/${GITEE_REPO}.wiki.git" \
                "https://gitee.com/${GITEE_OWNER}/${GITEE_REPO}.wiki.git" \
                "Gitee 需要网页端初始化一次：
  1. 打开 https://gitee.com/${GITEE_OWNER}/${GITEE_REPO}/wikis
  2. 点「创建」，随便填一个标题保存（内容稍后会被本脚本覆盖）
  3. 重新运行本脚本" || FAIL=1
            ;;
        github)
            TOKEN="$(get_github_token)"
            if [[ -z "$TOKEN" ]]; then
                echo "拿不到 GitHub 令牌。设置 GH_TOKEN=... 或先执行一次 git push 让 credential 记住。" >&2
                FAIL=1
                continue
            fi
            run_github() {
                sync_one "github" \
                    "https://x-access-token:${TOKEN}@github.com/${GITHUB_OWNER}/${GITHUB_REPO}.wiki.git" \
                    "https://github.com/${GITHUB_OWNER}/${GITHUB_REPO}.wiki" \
                    "GitHub 需要网页端初始化一次：
  1. 打开 https://github.com/${GITHUB_OWNER}/${GITHUB_REPO}/wiki
  2. 创建任意 Home 页并保存（内容稍后会被本脚本覆盖）
  3. 重新运行本脚本"
            }
            # GIT_HTTP_PROXY 设置时经代理访问 github.com
            if [[ -n "${GIT_HTTP_PROXY:-}" ]]; then
                (
                    export GIT_CONFIG_COUNT=1
                    export GIT_CONFIG_KEY_0=http.proxy
                    export GIT_CONFIG_VALUE_0="$GIT_HTTP_PROXY"
                    run_github
                ) || FAIL=1
            else
                run_github || FAIL=1
            fi
            ;;
        *)
            echo "未知目标: $t（可用值：gitee github）" >&2
            FAIL=1
            ;;
    esac
done

echo ""
if [[ "$FAIL" == "0" ]]; then
    echo "全部完成：
  Gitee:  https://gitee.com/${GITEE_OWNER}/${GITEE_REPO}/wikis
  GitHub: https://github.com/${GITHUB_OWNER}/${GITHUB_REPO}/wiki"
else
    echo "部分目标失败，请查看上方日志。" >&2
    exit 1
fi
