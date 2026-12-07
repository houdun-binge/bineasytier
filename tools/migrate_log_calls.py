#!/usr/bin/env python3
"""把 LogHelper::logX(msg, "Tag") 批量迁移到 bineasytier::log 的强类型通道入口。

原调用点的问题：分类信息是裸字符串，拼错不会报错，日志页也没法按模块聚合。
迁移后变成：

    LogHelper::logWarning(msg, "Config")
    ->  bineasytier::log::warning(bineasytier::log::Channel::Config, msg, "Config")

tag 仍然保留为第三参数，因此既有日志的来源名不会在界面上变样。

用法：
  python tools/migrate_log_calls.py --dry-run
  python tools/migrate_log_calls.py --apply
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# 历史 context 字符串 -> 新通道枚举
TAG_TO_CHANNEL = {
    "VpnRuntimeService": "Runtime",
    "VpnController": "Runtime",
    "DaemonRegister": "Daemon",
    "FrameProtocol": "Daemon",
    "FavoriteNode": "Storage",
    "Database": "Storage",
    "AutoStart": "Platform",
    "Settings": "Settings",
    "DangerousOperation": "Settings",
    "NetworkConfig": "Config",
    "Config": "Config",
    "UpdateCheck": "Update",
}

FUNC_MAP = {"logInfo": "info", "logWarning": "warning", "logError": "error"}

CALL_RE = re.compile(r"LogHelper::(logInfo|logWarning|logError)\s*\(")
INCLUDE_RE = re.compile(r'#include\s+"log/LogHelper\.h"')


def scan_string(text: str, start: int) -> int:
    """start 指向引号，返回闭合引号之后的位置。"""
    quote = text[start]
    i = start + 1
    while i < len(text):
        ch = text[i]
        if ch == "\\":
            i += 2
            continue
        if ch == quote:
            return i + 1
        i += 1
    return len(text)


def find_matching_paren(text: str, open_idx: int) -> int:
    """open_idx 指向 '('，返回与之配对的 ')' 下标；找不到返回 -1。"""
    depth = 0
    i = open_idx
    while i < len(text):
        ch = text[i]
        if ch in "\"'":
            i = scan_string(text, i)
            continue
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return -1


def split_args(text: str) -> list[str]:
    """按顶层逗号切分实参，忽略括号与字符串内部的逗号。"""
    args: list[str] = []
    depth = 0
    current: list[str] = []
    i = 0
    while i < len(text):
        ch = text[i]
        if ch in "\"'":
            end = scan_string(text, i)
            current.append(text[i:end])
            i = end
            continue
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        if ch == "," and depth == 0:
            args.append("".join(current).strip())
            current = []
            i += 1
            continue
        current.append(ch)
        i += 1
    tail = "".join(current).strip()
    if tail:
        args.append(tail)
    return args


def migrate_source(src: str) -> tuple[str, list[str]]:
    notes: list[str] = []
    out: list[str] = []
    pos = 0

    while True:
        m = CALL_RE.search(src, pos)
        if not m:
            out.append(src[pos:])
            break

        name = m.group(1)
        open_idx = m.end() - 1
        close_idx = find_matching_paren(src, open_idx)
        if close_idx < 0:
            notes.append(f"跳过未闭合调用: {name}")
            out.append(src[pos : m.end()])
            pos = m.end()
            continue

        inner = src[open_idx + 1 : close_idx]
        args = split_args(inner)

        tag: str | None = None
        if len(args) >= 2:
            last = args[-1]
            lm = re.fullmatch(r'"([A-Za-z0-9_]+)"', last)
            if lm:
                tag = lm.group(1)
                args = args[:-1]

        message = ", ".join(args)
        channel = TAG_TO_CHANNEL.get(tag or "", "Core")
        fn = FUNC_MAP[name]

        if tag:
            replacement = (
                f"bineasytier::log::{fn}(bineasytier::log::Channel::{channel}, {message}, "
                f'"{tag}")'
            )
        else:
            replacement = f"bineasytier::log::{fn}(bineasytier::log::Channel::{channel}, {message})"

        out.append(src[pos : m.start()])
        out.append(replacement)
        pos = close_idx + 1
        notes.append(f"{name}(...) -> {fn}({channel})")

    return "".join(out), notes


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--apply", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    args = ap.parse_args()
    apply = args.apply and not args.dry_run

    targets: list[Path] = []
    for pat in ("*.cpp", "*.h"):
        targets.extend(ROOT.glob(f"src/**/{pat}"))

    # 日志模块自身即将整体删除，不参与迁移
    targets = [p for p in targets if "src/log/" not in p.as_posix().replace("\\", "/")]

    total_calls = 0
    touched_files = 0
    for path in sorted(targets):
        src = path.read_text(encoding="utf-8")
        if "LogHelper" not in src:
            continue
        new, notes = migrate_source(src)
        new = INCLUDE_RE.sub('#include "log/LogBus.h"', new)
        if new == src:
            continue
        calls = len([n for n in notes if "->" in n])
        total_calls += calls
        touched_files += 1
        rel = path.relative_to(ROOT).as_posix()
        print(f"{'改写' if apply else '待改'} {rel}: {calls} 处")
        if apply:
            path.write_text(new, encoding="utf-8")

    print()
    print(f"{'已改写' if apply else '将改写'} {touched_files} 个文件，{total_calls} 处调用")
    if not apply:
        print("（dry-run，未落盘；加 --apply 执行）")
    return 0


if __name__ == "__main__":
    sys.exit(main())
