#!/usr/bin/env bash
#
# 把 docs/wiki/*.md 推送到 Gitee 的仓库 Wiki。
#
# 前提：Gitee 的 Wiki 仓库（<repo>.wiki.git）必须在网页端**首次创建过一次**，
#       因为它不允许手工创建（API 直接拒绝 `.wiki` 结尾的仓库名）。创建后
#       本脚本即可反复使用，把 docs/wiki/ 下的页面全量同步过去。
#
# 用法：
#   bash scripts/push_wiki.sh                 # 用 git credential 里存的令牌
#   GITEE_TOKEN=xxxx bash scripts/push_wiki.sh
#
# 首次创建入口：
#   https://gitee.com/Ru_Liu/bineasytier/wikis   → 点「创建」
#
set -euo pipefail

OWNER="${GITEE_OWNER:-Ru_Liu}"
REPO="${GITEE_REPO:-bineasytier}"
BRANCH="${WIKI_BRANCH:-master}"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WIKI_SRC="${SCRIPT_DIR}/../docs/wiki"

if [[ ! -d "$WIKI_SRC" ]]; then
    echo "找不到 wiki 源目录: $WIKI_SRC" >&2
    exit 1
fi

# 令牌：显式环境变量优先，否则从 git credential 取
TOKEN="${GITEE_TOKEN:-}"
if [[ -z "$TOKEN" ]]; then
    CREDS="$(printf 'protocol=https\nhost=gitee.com\n\n' | git credential fill 2>/dev/null || true)"
    TOKEN="$(printf '%s\n' "$CREDS" | sed -n 's/^password=//p')"
fi
if [[ -z "$TOKEN" ]]; then
    echo "拿不到 Gitee 令牌。设置 GITEE_TOKEN=... 或先执行一次 git push 让 credential 记住。" >&2
    exit 1
fi

WIKI_URL="https://gitee.com/${OWNER}/${REPO}.wiki.git"
AUTH_URL="https://oauth2:${TOKEN}@gitee.com/${OWNER}/${REPO}.wiki.git"

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

echo "== 1) 克隆 wiki 仓库"
if ! git clone --depth 1 "$AUTH_URL" "$TMP_DIR/wiki" 2>/dev/null; then
    cat >&2 <<EOF

wiki 仓库还不存在：${WIKI_URL}

Gitee 不允许脚本创建它，需要网页端初始化一次：
  1. 打开 https://gitee.com/${OWNER}/${REPO}/wikis
  2. 点「创建」，随便填一个标题保存（内容稍后会被本脚本覆盖）
  3. 重新运行本脚本

EOF
    exit 1
fi

echo "== 2) 同步页面"
cp -f "$WIKI_SRC"/*.md "$TMP_DIR/wiki/"

# PRUNE=1 时删除远端存在、但源目录里已没有的页面（下划线开头的
# _Sidebar / _Footer 之类模板文件保留）。默认不删，避免误删网页端手写的页。
if [[ "${PRUNE:-0}" == "1" ]]; then
    echo "   清理远端多余页面"
    for f in "$TMP_DIR"/wiki/*.md; do
        base="$(basename "$f")"
        case "$base" in
            _*) continue ;;
        esac
        [[ -f "$WIKI_SRC/$base" ]] || { echo "   - 删除 $base"; rm -f "$f"; }
    done
fi

cd "$TMP_DIR/wiki"
git add -A
if git diff --cached --quiet; then
    echo "   内容无变化，跳过提交"
    exit 0
fi

CHANGED="$(git diff --cached --name-only | tr '\n' ' ')"
git -c user.name="${GIT_AUTHOR_NAME:-RuLiu}" \
    -c user.email="${GIT_AUTHOR_EMAIL:-Ru_Liu@users.noreply.gitee.com}" \
    commit -q -m "docs(wiki): 同步 wiki 页面

${CHANGED}"

echo "== 3) 推送"
git push -q origin "HEAD:${BRANCH}"
echo "完成：https://gitee.com/${OWNER}/${REPO}/wikis"
