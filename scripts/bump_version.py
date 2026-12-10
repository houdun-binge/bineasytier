#!/usr/bin/env python3
"""统一同步 BinEasyTier 版本号。

用法：
    python scripts/bump_version.py 1.2.7          # 写入新版本
    python scripts/bump_version.py 1.2.7 --dry-run

同步位置：
    CMakeLists.txt                          project(BinEasyTier VERSION x.y.z)
    package/windows/package.nsi             !define APP_VERSION "x.y.z"
    package/windows/build_installer.sh      VERSION="${1:-x.y.z}"
    update.json                             version / title / page / downloads

不修改 update.json 的 notes 与 download 的 sha256/size：发布说明需要人工撰写，
资产哈希要在真正的安装包构建完成后由 scripts/verify_release_assets.py 校验。
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SEMVER = re.compile(r"^\d+\.\d+\.\d+$")


def fail(message: str) -> None:
    print(f"错误：{message}", file=sys.stderr)
    raise SystemExit(1)


def write_preserving_newlines(path: Path, text: str) -> None:
    """按原文件换行风格写回，避免在 Windows 上把 CRLF 整体改成 LF。"""
    raw = path.read_bytes()
    newline = "\r\n" if b"\r\n" in raw else "\n"
    normalized = text.replace("\r\n", "\n").replace("\n", newline)
    path.write_bytes(normalized.encode("utf-8"))


def patch_text(path: Path, pattern: str, replacement: str, label: str,
               dry_run: bool = False) -> bool:
    text = path.read_bytes().decode("utf-8")
    new_text, count = re.subn(pattern, replacement, text, count=1)
    if count != 1:
        fail(f"{path.relative_to(ROOT)} 中找不到{label}（模式：{pattern}）")
    if new_text == text:
        return False
    if not dry_run:
        write_preserving_newlines(path, new_text)
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description="统一同步仓库内版本号")
    parser.add_argument("version", help="新版本号，形如 1.2.7")
    parser.add_argument("--dry-run", action="store_true", help="只打印将要修改的内容")
    args = parser.parse_args()

    new_version = args.version.strip()
    if not SEMVER.match(new_version):
        fail(f"版本号格式不合法：{new_version}（应为 x.y.z）")

    update_path = ROOT / "update.json"
    try:
        update_data = json.loads(update_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        fail(f"无法读取 update.json：{exc}")
    old_version = str(update_data.get("version", "")).strip()
    if not SEMVER.match(old_version):
        fail(f"update.json 中的旧版本号不合法：{old_version!r}")

    # 不在这里提前返回：若此前只改了一部分文件（例如 update.json 已是新版本，
    # 但 CMakeLists.txt 仍是旧版本），继续执行可以把剩余文件补齐。
    changes: list[str] = []

    cmake = ROOT / "CMakeLists.txt"
    if patch_text(cmake, r"(project\(BinEasyTier VERSION )\d+\.\d+\.\d+",
                  rf"\g<1>{new_version}", "project(... VERSION ...)", dry_run=args.dry_run):
        changes.append("CMakeLists.txt")

    nsi = ROOT / "package/windows/package.nsi"
    if patch_text(nsi, r'(!define APP_VERSION ")\d+\.\d+\.\d+(")',
                  rf"\g<1>{new_version}\g<2>", "!define APP_VERSION", dry_run=args.dry_run):
        changes.append("package/windows/package.nsi")

    sh = ROOT / "package/windows/build_installer.sh"
    changed_sh = patch_text(sh, r'(VERSION="\$\{1:-)\d+\.\d+\.\d+(\}")',
                            rf"\g<1>{new_version}\g<2>", 'VERSION="${1:-...}"', dry_run=args.dry_run)
    changed_sh = patch_text(sh, r"(#   \./build_installer\.sh )\d+\.\d+\.\d+",
                            rf"\g<1>{new_version}", "用法注释中的版本号", dry_run=args.dry_run) or changed_sh
    if changed_sh:
        changes.append("package/windows/build_installer.sh")

    def bump_string(value: str) -> str:
        # 不能只用 \b：URL/文件名里的 v1.2.6、_v1.2.6_ 中，字母/下划线与
        # 数字之间没有单词边界，会漏改。这里直接替换任意 x.y.z，既能处理
        # 正常升级，也能修复“只改了一半”的仓库状态。
        return re.sub(r"(?<!\d)\d+\.\d+\.\d+(?!\d)", new_version, value)

    update_changed = False
    if update_data.get("version") != new_version:
        update_data["version"] = new_version
        update_changed = True
    for key in ("title", "page"):
        if isinstance(update_data.get(key), str):
            bumped = bump_string(update_data[key])
            if bumped != update_data[key]:
                update_data[key] = bumped
                update_changed = True
    for item in update_data.get("downloads", []):
        for key in ("name", "url"):
            if isinstance(item.get(key), str):
                bumped = bump_string(item[key])
                if bumped != item[key]:
                    item[key] = bumped
                    update_changed = True
    if update_changed:
        if not args.dry_run:
            write_preserving_newlines(
                update_path, json.dumps(update_data, ensure_ascii=False, indent=2) + "\n")
        changes.append("update.json")

    print(f"版本号：{old_version} -> {new_version}")
    if changes:
        for name in changes:
            print(f"  已更新 {'(dry-run) ' if args.dry_run else ''}{name}")
    else:
        print("  没有文件需要修改")
    print("提醒：请手动更新 update.json 的 notes 与 downloads[].sha256/size，")
    print("      并在构建安装包后运行 scripts/verify_release_assets.py 校验。")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())