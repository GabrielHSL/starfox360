#!/usr/bin/env python3
import argparse
import os
import struct
from pathlib import Path


def be32(data: bytes, offset: int) -> int:
    return struct.unpack_from(">I", data, offset)[0]


def safe_name(name: bytes) -> str:
    text = name.rstrip(b"\0").decode("shift_jis", errors="replace")
    text = text.replace("\\", "_").replace("\x00", "_")
    if text in ("", ".", ".."):
        raise ValueError("unsafe FST name")
    if os.sep != "/":
        text = text.replace("/", "_")
    return text


def read_iso(iso: Path) -> bytes:
    with iso.open("rb") as f:
        f.seek(0)
        header = f.read(0x460)
    if len(header) < 0x460:
        raise ValueError("ISO too short")
    if header[:6] != b"GSAE01":
        raise ValueError("not GSAE01 Star Fox Adventures USA 1.0")

    fst_offset = be32(header, 0x424)
    fst_length = be32(header, 0x428)
    with iso.open("rb") as f:
        f.seek(fst_offset)
        fst = f.read(fst_length)
    if len(fst) != fst_length:
        raise ValueError("truncated FST")
    return fst


def extract(iso: Path, output: Path, manifest: bool) -> tuple[int, int]:
    fst = read_iso(iso)
    entry_count = be32(fst, 8)
    if entry_count < 1:
        raise ValueError("invalid FST entry count")

    string_base = 12 + (entry_count - 1) * 12
    entries = []
    if string_base > len(fst):
        raise ValueError("invalid FST string table")

    for i in range(entry_count):
        pos = 0 if i == 0 else 12 + (i - 1) * 12
        word0 = be32(fst, pos)
        word1 = be32(fst, pos + 4)
        word2 = be32(fst, pos + 8)
        entries.append((word0, word1, word2))

    root = output / "files"
    root.mkdir(parents=True, exist_ok=True)

    manifest_lines = []

    def name_of(index: int) -> str:
        if index == 0:
            return ""
        name_offset = entries[index][0] & 0xFFFFFF
        start = string_base + name_offset
        end = fst.find(b"\0", start)
        if end < 0:
            end = len(fst)
        return safe_name(fst[start:end])

    def walk(dir_index: int, dir_path: Path, prefix: str):
        next_index = entries[dir_index][2]
        child = dir_index + 1
        while child < next_index:
            word0 = entries[child][0]
            is_dir = (word0 >> 24) != 0
            name = name_of(child)
            if is_dir:
                child_path = dir_path / name
                child_path.mkdir(parents=True, exist_ok=True)
                walk(child, child_path, prefix + name + "/")
                child = entries[child][2]
            else:
                offset = entries[child][1]
                length = entries[child][2]
                target = dir_path / name
                target.parent.mkdir(parents=True, exist_ok=True)
                with iso.open("rb") as src:
                    src.seek(offset)
                    data = src.read(length)
                if len(data) != length:
                    raise ValueError("truncated file: " + prefix + name)
                target.write_bytes(data)
                manifest_lines.append(f"{prefix}{name}\t0x{offset:08X}\t0x{length:X}")
                child += 1

    walk(0, root, "")

    sys_dir = output / "sys"
    sys_dir.mkdir(parents=True, exist_ok=True)
    with iso.open("rb") as src:
        src.seek(0)
        boot = src.read(0x440)
    (sys_dir / "boot.bin").write_bytes(boot)

    (output / "saves").mkdir(parents=True, exist_ok=True)

    file_count = sum(1 for entry in entries[1:] if (entry[0] >> 24) == 0)
    if manifest:
        (output / "files.manifest.tsv").write_text("path\tdisc_offset\tlength\n" + "\n".join(manifest_lines) + "\n", encoding="utf-8")
    return file_count, entry_count


def main() -> int:
    parser = argparse.ArgumentParser(description="Extract Star Fox Adventures GSAE01 ISO for Xbox 360 release")
    parser.add_argument("iso", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--manifest", action="store_true")
    args = parser.parse_args()

    if not args.iso.is_file():
        parser.error("ISO not found")
    args.output.mkdir(parents=True, exist_ok=True)
    files, entries = extract(args.iso, args.output, args.manifest)
    print(f"ok: {files} files, {entries} FST entries -> {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
