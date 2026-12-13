#!/usr/bin/env python3
"""Assemble the web flasher site from an ESP-IDF build.

Copies the page in web/ and the firmware binaries listed in build/flasher_args.json
into an output folder, and writes the ESP Web Tools manifest.json next to them.

Each binary is written at its own offset (no merged image), so the NVS partition
holding the leg calibration is left untouched unless the user chooses "Erase device".

Usage:
    python tools/make_web_flasher.py <build_dir> <out_dir> [--version VERSION]

Preview locally (Web Serial needs https or localhost):
    python -m http.server -d <out_dir> 8000   ->  http://localhost:8000
"""
import argparse
import datetime
import json
import shutil
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
WEB_SRC = REPO / "web"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("build_dir", type=Path, help="ESP-IDF build directory (contains flasher_args.json)")
    ap.add_argument("out_dir", type=Path, help="folder to write the site to (created or replaced)")
    ap.add_argument("--version", default="dev", help="version label shown on the page")
    args = ap.parse_args()

    flasher_args = args.build_dir / "flasher_args.json"
    if not flasher_args.is_file():
        sys.exit(f"error: {flasher_args} not found; build the firmware first (idf.py build)")
    fa = json.loads(flasher_args.read_text(encoding="utf-8"))

    chip = fa.get("extra_esptool_args", {}).get("chip", "")
    if chip != "esp32s3":
        sys.exit(f"error: expected an esp32s3 build, found '{chip}'")

    if args.out_dir.exists():
        shutil.rmtree(args.out_dir)
    shutil.copytree(WEB_SRC, args.out_dir)
    fw_dir = args.out_dir / "firmware"
    fw_dir.mkdir()

    parts = []
    for offset_str, rel in sorted(fa["flash_files"].items(), key=lambda kv: int(kv[0], 16)):
        src = args.build_dir / rel
        if not src.is_file():
            sys.exit(f"error: {src} listed in flasher_args.json is missing")
        dst = fw_dir / Path(rel).name
        shutil.copyfile(src, dst)
        parts.append({"path": f"firmware/{dst.name}", "offset": int(offset_str, 16), "size": dst.stat().st_size})

    manifest = {
        "name": "PerPetro-Xiao",
        "version": args.version,
        "build_date": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
        "new_install_prompt_erase": True,
        "builds": [{"chipFamily": "ESP32-S3", "parts": parts}],
    }
    (args.out_dir / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    total = sum(p["size"] for p in parts)
    print(f"web flasher written to {args.out_dir} ({len(parts)} parts, {total / 1048576:.1f} MB, version {args.version})")
    for p in parts:
        print(f"  0x{p['offset']:06x}  {p['path']}  {p['size']} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
