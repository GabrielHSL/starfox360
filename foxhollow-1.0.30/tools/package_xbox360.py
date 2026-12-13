#!/usr/bin/env python3
import argparse
import shutil
from pathlib import Path


def copy_optional(source: Path, target: Path) -> None:
    if source.is_dir():
        shutil.copytree(source, target, dirs_exist_ok=True)
    elif source.is_file():
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, target)


def main() -> int:
    parser = argparse.ArgumentParser(description="Package StarFox360 launch folder")
    parser.add_argument("xex", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    if not args.xex.is_file():
        parser.error("XEX not found")
    if not args.data.is_dir():
        parser.error("Extracted data directory not found")

    args.output.mkdir(parents=True, exist_ok=True)
    shutil.copy2(args.xex, args.output / "default.xex")

    for directory in ("sys", "files", "saves"):
        source = args.data / directory
        target = args.output / directory
        if source.is_dir():
            shutil.copytree(source, target, dirs_exist_ok=True)
        else:
            target.mkdir(parents=True, exist_ok=True)

    copy_optional(args.data / "files.manifest.tsv", args.output / "files.manifest.tsv")

    critical = args.output / "files" / "ANIMCURV.bin"
    if not critical.is_file():
        critical = args.output / "files" / "animtest" / "ANIMCURV.bin"
    if not critical.is_file():
        print("warning: no critical ANIMCURV sample found")

    print(f"ok: package {args.output}")
    print(f"  default.xex: {args.output.joinpath('default.xex').stat().st_size} bytes")
    print(f"  files: {sum(1 for p in args.output.joinpath('files').rglob('*') if p.is_file())}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
