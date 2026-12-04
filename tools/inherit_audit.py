#!/usr/bin/env python3
"""继承面审计：统计当前 HEAD 中逐字节继承自分叉基线的代码量。

判据：对每个源文件，取基线版本与当前版本做行级序列比对，
matching blocks 的行数即为"原封不动继承"的行数。
文件若在基线中不存在，则视为全新自研。

用法：
  python tools/inherit_audit.py                 # 汇总 + 按模块
  python tools/inherit_audit.py --files         # 明细（按继承行数降序）
  python tools/inherit_audit.py --top 20
"""
from __future__ import annotations

import argparse
import subprocess
import sys
from collections import defaultdict
from difflib import SequenceMatcher

BASE = "581e724"
EXTS = (".cpp", ".h", ".hpp", ".qml", ".js")


def git(*args: str) -> bytes:
    return subprocess.run(["git", *args], capture_output=True, check=True).stdout


def list_files(rev: str) -> list[str]:
    out = git("ls-tree", "-r", "--name-only", rev).decode("utf-8", "replace")
    return [p for p in out.splitlines() if p.endswith(EXTS)]


def read_at(rev: str, path: str) -> str | None:
    r = subprocess.run(["git", "show", f"{rev}:{path}"], capture_output=True)
    if r.returncode != 0:
        return None
    return r.stdout.decode("utf-8", "replace")


def inherited_lines(base_text: str, cur_text: str) -> int:
    a = base_text.splitlines()
    b = cur_text.splitlines()
    if not a or not b:
        return 0
    sm = SequenceMatcher(None, a, b, autojunk=False)
    return sum(block.size for block in sm.get_matching_blocks())


def module_of(path: str) -> str:
    parts = path.split("/")
    if parts[0] == "src" and len(parts) > 1:
        if parts[1] in {"core", "qml", "app"} and len(parts) > 2:
            return f"src/{parts[1]}/{parts[2]}"
        return f"src/{parts[1]}"
    if parts[0] == "resources":
        return "resources"
    return parts[0]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--files", action="store_true")
    ap.add_argument("--top", type=int, default=0)
    args = ap.parse_args()

    cur_files = list_files("HEAD")
    base_files = set(list_files(BASE))

    rows = []
    for path in cur_files:
        cur = read_at("HEAD", path)
        if cur is None:
            continue
        total = len(cur.splitlines())
        if path not in base_files:
            inherited = 0
        else:
            base = read_at(BASE, path)
            inherited = inherited_lines(base or "", cur)
        rows.append((path, total, inherited))

    rows.sort(key=lambda r: -r[2])
    total_lines = sum(r[1] for r in rows)
    total_inh = sum(r[2] for r in rows)
    touched = [r for r in rows if r[2] > 0]

    print(f"基线 {BASE}")
    print(f"源文件 {len(rows)} 个，总行 {total_lines}")
    print(f"逐字节继承 {total_inh} 行 ({total_inh * 100.0 / max(total_lines, 1):.1f}%)")
    print(f"仍含继承的文件 {len(touched)} 个")
    print()

    by_mod: dict[str, list[int]] = defaultdict(lambda: [0, 0, 0])
    for path, total, inh in rows:
        m = by_mod[module_of(path)]
        m[0] += total
        m[1] += inh
        m[2] += 1
    print(f"{'模块':<34}{'行数':>7}{'继承':>7}{'占比':>8}{'文件':>6}")
    for mod, (total, inh, cnt) in sorted(by_mod.items(), key=lambda kv: -kv[1][1]):
        pct = inh * 100.0 / max(total, 1)
        print(f"{mod:<34}{total:>7}{inh:>7}{pct:>7.0f}%{cnt:>6}")

    if args.files or args.top:
        print()
        n = args.top if args.top else len(touched)
        print(f"{'文件':<58}{'行':>6}{'继承':>6}{'占比':>7}")
        for path, total, inh in touched[:n]:
            pct = inh * 100.0 / max(total, 1)
            print(f"{path:<58}{total:>6}{inh:>6}{pct:>6.0f}%")

    return 0


if __name__ == "__main__":
    sys.exit(main())
