#!/usr/bin/env python3
import argparse
from pathlib import Path


def find_case_insensitive(root: Path, relative: str) -> Path | None:
    current = root
    for component in relative.replace("\\", "/").split("/"):
        if not component:
            continue
        found = None
        if current.is_dir():
            for child in current.iterdir():
                if child.name.lower() == component.lower():
                    found = child
                    break
        if found is None:
            return None
        current = found
    return current if current.exists() else None


def main() -> int:
    parser = argparse.ArgumentParser(description="Validate StarFox360 launch folder")
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()

    required_directories = ("sys", "files", "saves")
    failures = []

    xex = args.folder / "default.xex"
    if not xex.is_file():
        failures.append("missing default.xex")
    for directory in required_directories:
        if not (args.folder / directory).is_dir():
            failures.append("missing " + directory + "/")

    for relative in (
        "files/animtest/ANIMCURV.bin",
        "files/arwing/ANIM.BIN",
        "files/audio/data/Music.bin",
        "files/audio/starfoxm.sam",
    ):
        if find_case_insensitive(args.folder, relative) is None:
            failures.append("missing " + relative)

    if failures:
        for failure in failures:
            print("FAIL " + failure)
        return 1

    file_count = sum(1 for path in (args.folder / "files").rglob("*") if path.is_file())
    print(f"ok: default.xex={xex.stat().st_size} bytes files={file_count}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
