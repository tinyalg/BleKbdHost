#!/usr/bin/env python3
"""Verify ESP-IDF packed component/example archives and manifest versions."""

from __future__ import annotations

import argparse
import configparser
import json
import pathlib
import sys
import tarfile
import yaml

REQUIRED_COMP_FILES = {
    "CMakeLists.txt",
    "idf_component.yml",
    "LICENSE",
    "README.md",
    "src/BleKbdHost.h",
    "src/BleKbdHost.cpp",
    "src/internal/BleKbdHid.cpp",
    "src/internal/BleKbdHid.h",
    "src/internal/BleKbdLabels.h",
}

ALLOWED_ROOT_FILES = {
    "CMakeLists.txt",
    "idf_component.yml",
    "LICENSE",
    "README.md",
}

ALLOWED_SRC_EXTS = {".h", ".hpp", ".c", ".cpp", ".ipp", ".tpp"}

REQUIRED_EX_FILES = {
    "idf_quickstart/CMakeLists.txt",
    "idf_quickstart/README.md",
    "idf_quickstart/sdkconfig.defaults",
    "idf_quickstart/main/CMakeLists.txt",
    "idf_quickstart/main/idf_component.yml",
    "idf_quickstart/main/idf_quickstart.cpp",
    "idf_shared_stack/CMakeLists.txt",
    "idf_shared_stack/README.md",
    "idf_shared_stack/sdkconfig.defaults",
    "idf_shared_stack/main/CMakeLists.txt",
    "idf_shared_stack/main/app_gatt_server.cpp",
    "idf_shared_stack/main/app_gatt_server.h",
    "idf_shared_stack/main/idf_component.yml",
    "idf_shared_stack/main/idf_shared_stack.cpp",
}


def norm_path(raw: str) -> str:
    parts = [p for p in pathlib.PurePosixPath(raw).parts if p not in ("/", ".")]
    return "/".join(parts)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--dist-dir",
        default="dist",
        type=pathlib.Path,
        help="Directory containing .tgz archives created by 'compote component pack'",
    )
    parser.add_argument(
        "--expected-tag",
        default="",
        help="Git tag name (e.g. v0.5.0 or 0.5.0) to match against manifest versions",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()

    # 1. Version consistency check across all three manifests
    with open("idf_component.yml", encoding="utf-8") as f:
        idf_meta = yaml.safe_load(f)
    idf_ver = str(idf_meta.get("version", "")).strip()

    with open("library.json", encoding="utf-8") as f:
        pio_ver = str(json.load(f).get("version", "")).strip()

    cp = configparser.ConfigParser(interpolation=None)
    with open("library.properties", encoding="utf-8") as f:
        cp.read_string("[root]\n" + f.read())
    ard_ver = cp["root"]["version"].strip()

    if not (idf_ver == pio_ver == ard_ver):
        print(
            f"ERROR: Version mismatch: idf_component.yml ({idf_ver}), "
            f"library.json ({pio_ver}), library.properties ({ard_ver})",
            file=sys.stderr,
        )
        return 1

    if args.expected_tag:
        raw_tag = args.expected_tag.strip()
        tag_ver = raw_tag.removeprefix("v")
        if idf_ver != tag_ver:
            print(
                f"ERROR: Tag mismatch: git tag ({raw_tag}) != idf_component.yml ({idf_ver})",
                file=sys.stderr,
            )
            return 1
        print(f"OK: Tag and all manifest versions matched ({idf_ver})")
    else:
        print(f"OK: All manifest versions matched ({idf_ver})")

    # 2. Component archive check
    comp_archives = sorted(
        p for p in args.dist_dir.glob("blekbdhost_*.tgz") if not p.name.endswith("_examples.tgz")
    )
    ex_archives = sorted(args.dist_dir.glob("blekbdhost_*_examples.tgz"))

    if len(comp_archives) != 1:
        print(f"ERROR: Expected 1 component archive, found: {comp_archives}", file=sys.stderr)
        return 1

    with tarfile.open(comp_archives[0], "r:gz") as tf:
        comp_files = {norm_path(m.name) for m in tf.getmembers() if m.isfile()}

    print(f"Packed files in {comp_archives[0].name}:")
    for name in sorted(comp_files):
        print(f"  {name}")

    missing_comp = sorted(REQUIRED_COMP_FILES - comp_files)
    if missing_comp:
        print(f"ERROR: Missing required files in component archive: {missing_comp}", file=sys.stderr)
        return 1

    unexpected_comp: list[str] = []
    for f in sorted(comp_files):
        p = pathlib.PurePosixPath(f)
        if any(part.startswith(".") for part in p.parts):
            unexpected_comp.append(f)
        elif len(p.parts) == 1 and p.parts[0] not in ALLOWED_ROOT_FILES:
            unexpected_comp.append(f)
        elif len(p.parts) > 1 and (p.parts[0] != "src" or p.suffix.lower() not in ALLOWED_SRC_EXTS):
            unexpected_comp.append(f)

    if unexpected_comp:
        print(f"ERROR: Unexpected files in component archive: {unexpected_comp}", file=sys.stderr)
        return 1

    # 3. Examples archive check
    if len(ex_archives) != 1:
        print(f"ERROR: Expected 1 examples archive, found: {ex_archives}", file=sys.stderr)
        return 1

    with tarfile.open(ex_archives[0], "r:gz") as tf:
        ex_files = {norm_path(m.name) for m in tf.getmembers() if m.isfile()}

    print(f"Packed files in {ex_archives[0].name}:")
    for name in sorted(ex_files):
        print(f"  {name}")

    ex_rel_files = {"/".join(pathlib.PurePosixPath(f).parts[1:]) for f in ex_files}
    if ex_rel_files != REQUIRED_EX_FILES:
        missing_ex = sorted(REQUIRED_EX_FILES - ex_rel_files)
        extra_ex = sorted(ex_rel_files - REQUIRED_EX_FILES)
        print(
            f"ERROR: Examples archive mismatch (missing={missing_ex}, unexpected={extra_ex})",
            file=sys.stderr,
        )
        return 1

    print("OK: Component and examples archives verified.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
