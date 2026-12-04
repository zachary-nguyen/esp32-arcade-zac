#!/usr/bin/env python3
"""Build a bounded Arcade v1 package from a Lua source and manifest JSON."""
import argparse
import hashlib
import json
import pathlib
import re
import struct

HEADER_BYTES = 241
DIGEST_OFFSET = 33
WORLD_OFFSET = 65
WORLD_BYTES = 44
RESERVED = {"tcg_tracker"}
ORIENTATIONS = {"landscape": 0, "portrait": 1}
CONTROLS = {"action_only": 0, "tetris": 1, "shooter": 2, "racing": 3, "rhythm": 4}


def field(value, limit, title=False):
    if not isinstance(value, str) or not value or len(value) > limit:
        raise ValueError(f"field must have 1–{limit} characters")
    data = value.encode("ascii")
    if title:
        if any(c < 32 or c > 126 for c in data):
            raise ValueError("title must use printable ASCII")
    elif not re.fullmatch(r"[a-z0-9_-]+", value):
        raise ValueError("ID must use lowercase letters, digits, underscores or hyphens")
    return data.ljust(limit + 1, b"\0")


def build(manifest, source):
    if manifest.get("schema_version") != 1 or manifest.get("api_version") != 1 or manifest.get("runtime") != "lua":
        raise ValueError("requires schema_version=1, api_version=1, runtime=lua")
    if not 0 < len(source) <= 32768 or source.startswith(b"\x1b"):
        raise ValueError("source must be nonempty Lua text of at most 32 KiB")
    source.decode("utf-8")
    package_id = manifest["id"]
    if package_id in RESERVED:
        raise ValueError("reserved built-in ID")
    version = manifest["version"]
    if type(version) is not int or not 1 <= version <= 0xffffffff:
        raise ValueError("version must be a positive uint32")
    worlds = manifest["worlds"]
    if not 1 <= len(worlds) <= 4 or len({w["id"] for w in worlds}) != len(worlds):
        raise ValueError("requires 1–4 unique world IDs")
    header = bytearray(HEADER_BYTES)
    struct.pack_into("<8sHIIB", header, 0, b"ARCADE1\0", 1, version, len(source), len(worlds))
    header[19:33] = field(package_id, 13)
    for i, world in enumerate(worlds):
        if "legacy_score_key" in world:
            raise ValueError("user packages cannot access legacy score keys")
        start = WORLD_OFFSET + i * WORLD_BYTES
        variant = world.get("variant", 0)
        if type(variant) is not int or not 0 <= variant <= 255:
            raise ValueError("variant must be a uint8")
        header[start:start+WORLD_BYTES] = (
            field(world["id"], 15) + field(world["title"], 24, title=True)
            + bytes([variant, ORIENTATIONS[world["orientation"]], CONTROLS[world["controls"]]])
        )
    header[DIGEST_OFFSET:DIGEST_OFFSET+32] = hashlib.sha256(
        header[:DIGEST_OFFSET] + header[DIGEST_OFFSET+32:] + source
    ).digest()
    return bytes(header) + source


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=pathlib.Path)
    parser.add_argument("output", type=pathlib.Path)
    args = parser.parse_args()
    try:
        manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
        entry = manifest.get("entry", "main.lua")
        if not isinstance(entry, str) or pathlib.Path(entry).name != entry:
            raise ValueError("entry must be a filename beside the manifest")
        source = (args.manifest.parent / entry).read_bytes()
        data = build(manifest, source)
        args.output.write_bytes(data)
    except (OSError, ValueError, KeyError, TypeError) as exc:
        parser.error(str(exc))
    print(f"Created {args.output} ({len(data)} bytes)")


if __name__ == "__main__":
    main()
