#!/usr/bin/env python3
"""校验 BinEasyTier 发布元数据与已发布资产。

三种模式（可组合）：

    # 1) 离线一致性检查：版本号同步、文件名/URL 含版本、sha256 格式、size 合法
    python scripts/verify_release_assets.py --check-consistency

    # 2) 校验本地产物（NAME=PATH，可重复）
    python scripts/verify_release_assets.py \
        --local bineasytier_v1.2.6_windows_amd64_setup.exe=dist/bineasytier_v1.2.6_windows_amd64_setup.exe \
        --local BinEasyTier-1.2.6.exe=dist/BinEasyTier-1.2.6.exe

    # 3) 下载 update.json 中的远端资产并核对 size + sha256
    python scripts/verify_release_assets.py --url

未指定任何模式时等价于 --check-consistency。
任一校验失败都会以非零码退出，可直接用于 CI。
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SEMVER = re.compile(r"^\d+\.\d+\.\d+$")
SHA256 = re.compile(r"^[0-9a-f]{64}$")
CHUNK = 1024 * 1024


def fail(messages: list[str]) -> None:
    print("\n校验失败：", file=sys.stderr)
    for message in messages:
        print(f"  - {message}", file=sys.stderr)
    raise SystemExit(1)


def read_repo_version() -> str:
    text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    match = re.search(r"project\(BinEasyTier VERSION (\d+\.\d+\.\d+)", text)
    if not match:
        fail(["CMakeLists.txt 中找不到 project(... VERSION ...)"])
    return match.group(1)


def read_nsi_version() -> str:
    text = (ROOT / "package/windows/package.nsi").read_text(encoding="utf-8")
    match = re.search(r'!define APP_VERSION "(\d+\.\d+\.\d+)"', text)
    if not match:
        fail(["package/windows/package.nsi 中找不到 !define APP_VERSION"])
    return match.group(1)


def read_installer_script_version() -> str:
    text = (ROOT / "package/windows/build_installer.sh").read_text(encoding="utf-8")
    match = re.search(r'VERSION="\$\{1:-(\d+\.\d+\.\d+)\}"', text)
    if not match:
        fail(["package/windows/build_installer.sh 中找不到 VERSION 默认值"])
    return match.group(1)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(CHUNK), b""):
            digest.update(chunk)
    return digest.hexdigest()


def sha256_url(url: str, timeout: float) -> tuple[int, str]:
    digest = hashlib.sha256()
    size = 0
    request = urllib.request.Request(url, headers={"User-Agent": "BinEasyTier-ReleaseVerifier/1.0"})
    with urllib.request.urlopen(request, timeout=timeout) as response:
        while True:
            chunk = response.read(CHUNK)
            if not chunk:
                break
            size += len(chunk)
            digest.update(chunk)
    return size, digest.hexdigest()


def check_consistency(update: dict, problems: list[str]) -> None:
    version = str(update.get("version", "")).strip()
    if not SEMVER.match(version):
        problems.append(f"update.json version 不合法：{version!r}")
        return

    for label, value in (
        ("CMakeLists.txt", read_repo_version()),
        ("package/windows/package.nsi", read_nsi_version()),
        ("package/windows/build_installer.sh", read_installer_script_version()),
    ):
        if value != version:
            problems.append(f"{label} 版本 {value} 与 update.json {version} 不一致")

    if version not in str(update.get("page", "")):
        problems.append(f"update.json page 未包含版本号 {version}")

    downloads = update.get("downloads")
    if not isinstance(downloads, list) or not downloads:
        problems.append("update.json downloads 为空或格式错误")
        return

    for index, item in enumerate(downloads):
        prefix = f"downloads[{index}]"
        if not isinstance(item, dict):
            problems.append(f"{prefix} 不是对象")
            continue
        name = str(item.get("name", ""))
        if version not in name:
            problems.append(f"{prefix}.name 未包含版本号：{name}")
        if version not in str(item.get("url", "")):
            problems.append(f"{prefix}.url 未包含版本号：{item.get('url')}")
        digest = str(item.get("sha256", ""))
        if not SHA256.match(digest):
            problems.append(f"{prefix}.sha256 不是 64 位小写十六进制：{digest!r}")
        size = item.get("size")
        if not isinstance(size, int) or size <= 0:
            problems.append(f"{prefix}.size 不是正整数：{size!r}")


def check_local(update: dict, mapping: dict[str, Path], problems: list[str]) -> None:
    by_name = {str(item.get("name")): item for item in update.get("downloads", [])
               if isinstance(item, dict)}
    for name, path in mapping.items():
        item = by_name.get(name)
        if item is None:
            problems.append(f"update.json 中没有名为 {name} 的下载项")
            continue
        if not path.is_file():
            problems.append(f"本地文件不存在：{path}")
            continue
        size = path.stat().st_size
        digest = sha256_file(path)
        if size != item.get("size"):
            problems.append(f"{name} 大小不匹配：本地 {size}，update.json {item.get('size')}")
        if digest != item.get("sha256"):
            problems.append(f"{name} sha256 不匹配：本地 {digest}，update.json {item.get('sha256')}")
        if size == item.get("size") and digest == item.get("sha256"):
            print(f"OK  {name}  size={size}  sha256={digest}")


def check_urls(update: dict, timeout: float, problems: list[str]) -> None:
    for item in update.get("downloads", []):
        if not isinstance(item, dict):
            continue
        name = str(item.get("name", ""))
        url = str(item.get("url", ""))
        print(f"下载校验：{name} <- {url}")
        try:
            size, digest = sha256_url(url, timeout)
        except Exception as exc:  # noqa: BLE001 - 网络错误统一报告
            problems.append(f"{name} 下载失败：{exc}")
            continue
        if size != item.get("size"):
            problems.append(f"{name} 远端大小不匹配：远端 {size}，update.json {item.get('size')}")
        if digest != item.get("sha256"):
            problems.append(f"{name} 远端 sha256 不匹配：远端 {digest}，update.json {item.get('sha256')}")
        if size == item.get("size") and digest == item.get("sha256"):
            print(f"OK  {name}  size={size}  sha256={digest}")


def main() -> int:
    parser = argparse.ArgumentParser(description="校验发布元数据与资产")
    parser.add_argument("--update-json", default=str(ROOT / "update.json"),
                        help="update.json 路径（默认仓库根目录）")
    parser.add_argument("--check-consistency", action="store_true",
                        help="离线一致性检查（默认模式）")
    parser.add_argument("--local", action="append", default=[], metavar="NAME=PATH",
                        help="校验本地产物，可重复")
    parser.add_argument("--url", action="store_true", help="下载远端资产并校验")
    parser.add_argument("--timeout", type=float, default=300.0, help="网络超时秒数（默认 300）")
    args = parser.parse_args()

    update_path = Path(args.update_json)
    try:
        update = json.loads(update_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        fail([f"无法读取 {update_path}：{exc}"])

    do_consistency = args.check_consistency or (not args.local and not args.url)
    problems: list[str] = []

    if do_consistency:
        check_consistency(update, problems)

    mapping: dict[str, Path] = {}
    for raw in args.local:
        name, sep, path = raw.partition("=")
        if not sep or not name or not path:
            fail([f"--local 参数格式应为 NAME=PATH：{raw}"])
        mapping[name] = Path(path)

    if mapping:
        check_local(update, mapping, problems)

    if args.url:
        check_urls(update, args.timeout, problems)

    if problems:
        fail(problems)
    print("全部校验通过")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())