#!/usr/bin/env python3
"""Overlay ReplyBot onto the pinned, non-revoked Meshtastic 2.8.2 source."""

import argparse
from pathlib import Path
import shutil
import subprocess

FIRMWARE_SHA = "d5f16191ca28b01b5024f590f04a67f25d66f1b1"
FIRMWARE_VERSION = "2.8.2.d5f1619"
ENVIRONMENT = "rak3401-1watt"
MODULE_FILES = ("ReplyBotModule.cpp", "ReplyBotModule.h", "ReplyBotLogic.h")


def git_sha(path):
    return subprocess.check_output(["git", "-C", str(path), "rev-parse", "HEAD"], text=True).strip()


def prepare(firmware):
    if git_sha(firmware) != FIRMWARE_SHA:
        raise SystemExit(f"Expected Meshtastic {FIRMWARE_VERSION} ({FIRMWARE_SHA}); refusing another source version")
    source = Path(__file__).resolve().parents[1]
    for name in MODULE_FILES:
        shutil.copy2(source / name, firmware / "src/modules" / name)
    variant = firmware / "variants/nrf52840/rak3401_1watt/variant.h"
    override = "\n// Enable the custom ReplyBot module for this build.\n#undef MESHTASTIC_EXCLUDE_REPLYBOT\n"
    original = variant.read_text()
    if override not in original:
        variant.write_text(original + override)
    print(f"Installed ReplyBot and enabled it for {ENVIRONMENT} on Meshtastic {FIRMWARE_VERSION}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("firmware", type=Path)
    prepare(parser.parse_args().firmware.resolve())
