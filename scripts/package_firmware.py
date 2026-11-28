#!/usr/bin/env python3
"""Package only the intended board's app firmware, with provenance and SHA256."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil

from prepare_firmware import ENVIRONMENT, FIRMWARE_SHA, FIRMWARE_VERSION, MODULE_FILES, git_sha


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def package(firmware, output):
    if git_sha(firmware) != FIRMWARE_SHA:
        raise SystemExit("Unexpected firmware source revision")
    source = Path(__file__).resolve().parents[1]
    stem = f"firmware-{ENVIRONMENT}-{FIRMWARE_VERSION}"
    release = firmware / "release"
    elf = release / f"{stem}.elf"
    if b"Mic Check for %s:" not in elf.read_bytes():
        raise SystemExit("ReplyBot sender-identification format is missing from the built ELF")
    source_hashes = {}
    for name in MODULE_FILES:
        source_hashes[name] = sha256(source / name)
        if source_hashes[name] != sha256(firmware / "src/modules" / name):
            raise SystemExit(f"Built source differs from ReplyBot checkout: {name}")
    output.mkdir(parents=True, exist_ok=False)
    for name in (f"{stem}.uf2", f"{stem}-ota.zip"):
        shutil.copy2(release / name, output / name)
    manifest = {
        "firmware_version": FIRMWARE_VERSION,
        "firmware_commit": FIRMWARE_SHA,
        "replybot_commit": git_sha(source),
        "environment": ENVIRONMENT,
        "module_sha256": source_hashes,
        "hardware_validation": "PENDING: bench radio tests required before tower deployment",
    }
    (output / "BUILD_INFO.json").write_text(json.dumps(manifest, indent=2) + "\n")
    shutil.copy2(source / "docs/DEPLOYMENT.md", output / "DEPLOYMENT.md")
    files = sorted(output.iterdir())
    (output / "SHA256SUMS").write_text("".join(f"{sha256(path)}  {path.name}\n" for path in files))
    print(f"Packaged {stem} with source versions and SHA256 checksums in {output}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("firmware", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    package(args.firmware.resolve(), args.output.resolve())
