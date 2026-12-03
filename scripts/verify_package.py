#!/usr/bin/env python3
"""Verify PlatformIO packed archive versions and file allowlist."""

from __future__ import annotations

import argparse
import configparser
import json
import pathlib
import sys
import tarfile

REQUIRED_BASE_FILES = {
    "library.json",
    "library.properties",
    "README.md",
    "LICENSE",
    "src/BleKbdHost.h",
    "src/BleKbdHost.cpp",
}

ALLOWED_ROOT_FILES = {
    "library.json",
    "library.properties",
    "README.md",
    "LICENSE",
}

ALLOWED_SRC_EXTS = {".h", ".hpp", ".c", ".cpp", ".ipp", ".tpp"}


def normalize_posix_path(raw_path: str) -> str:
    parts = [p for p in pathlib.PurePosixPath(raw_path).parts if p not in ("/", ".")]
    return "/".join(parts)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--archive-dir",
        required=True,
        type=pathlib.Path,
        help="Directory containing the .tar.gz created by 'pio pkg pack'",
    )
    parser.add_argument(
        "--expected-tag",
        default="",
        help="Git tag name (e.g. v0.3.0 or 0.3.0) to match against manifest versions",
    )
    parser.add_argument(
        "--github-output",
        type=pathlib.Path,
        default=None,
        help="Path to GITHUB_OUTPUT file to export 'archive=<path>'",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()

    # 1. バージョン整合性チェック
    with open("library.json", encoding="utf-8") as f:
        pio_meta = json.load(f)
    pio_ver = pio_meta["version"].strip()

    cp = configparser.ConfigParser(interpolation=None)
    with open("library.properties", encoding="utf-8") as f:
        cp.read_string("[root]\n" + f.read())
    ard_ver = cp["root"]["version"].strip()

    if pio_ver != ard_ver:
        print(
            f"ERROR: Version mismatch: library.json ({pio_ver}) != library.properties ({ard_ver})",
            file=sys.stderr,
        )
        return 1

    if args.expected_tag:
        raw_tag = args.expected_tag.strip()
        tag_ver = raw_tag.removeprefix("v")
        if pio_ver != tag_ver:
            print(
                f"ERROR: Tag mismatch: git tag ({raw_tag}) != library.json ({pio_ver})",
                file=sys.stderr,
            )
            return 1
        print(f"OK: Tag and manifest versions matched ({pio_ver})")
    else:
        print(f"OK: Manifest versions matched ({pio_ver})")

    # 2. アーカイブの特定と展開リスト取得
    archives = sorted(args.archive_dir.glob("*.tar.gz"))
    if len(archives) != 1:
        print(
            f"ERROR: Expected exactly 1 .tar.gz in {args.archive_dir}, found: {[str(a) for a in archives]}",
            file=sys.stderr,
        )
        return 1
    archive_path = archives[0]

    files: set[str] = set()
    non_regular: list[str] = []
    with tarfile.open(archive_path, "r:gz") as tar:
        for member in tar.getmembers():
            if member.isdir():
                continue
            norm = normalize_posix_path(member.name)
            if not norm:
                continue
            if not member.isfile():
                non_regular.append(norm)
            else:
                files.add(norm)

    print(f"Packed files in {archive_path.name}:")
    for name in sorted(files):
        print(f"  {name}")

    if non_regular:
        print(
            f"ERROR: Non-regular files (symlinks, etc.) in package: {sorted(non_regular)}",
            file=sys.stderr,
        )
        return 1

    # 3. 必須ファイルの存在チェック（examples は library.json から動的取得）
    example_files: set[str] = set()
    for ex in pio_meta.get("examples", []):
        base = normalize_posix_path(ex["base"])
        for fname in ex.get("files", []):
            example_files.add(f"{base}/{normalize_posix_path(fname)}")

    required_files = REQUIRED_BASE_FILES | example_files
    missing = sorted(required_files - files)
    if missing:
        print(f"ERROR: Missing required files in package: {missing}", file=sys.stderr)
        return 1

    # 4. allowlist 外のファイル・隠しファイルの混入チェック
    unexpected: list[str] = []
    for f in sorted(files):
        p = pathlib.PurePosixPath(f)
        parts = p.parts

        if any(part.startswith(".") for part in parts):
            unexpected.append(f)
        elif len(parts) == 1:
            if parts[0] not in ALLOWED_ROOT_FILES:
                unexpected.append(f)
        elif parts[0] == "src":
            if p.suffix.lower() not in ALLOWED_SRC_EXTS:
                unexpected.append(f)
        elif parts[0] == "examples":
            if f not in example_files:
                unexpected.append(f)
        else:
            unexpected.append(f)

    if unexpected:
        print(f"ERROR: Unexpected files in package: {unexpected}", file=sys.stderr)
        return 1

    if args.github_output:
        with open(args.github_output, "a", encoding="utf-8") as out:
            out.write(f"archive={archive_path}\n")

    print(f"OK: Archive contents verified ({archive_path})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
