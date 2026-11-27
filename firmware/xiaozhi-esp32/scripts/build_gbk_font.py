#!/usr/bin/env python3
"""Build the car-robot GBK text font as an LVGL CBIN asset.

The GBK codec supplies the full 20,902-CJK-character set plus its 889
non-CJK symbols.  ASCII, Latin-1/Extended-A and the common punctuation /
symbol blocks are added explicitly so the font can also render everyday
non-Chinese text without falling back to the server.
"""

from __future__ import annotations

import argparse
import importlib.util
import os
import sys
from pathlib import Path

from fontTools.ttLib import TTFont


def load_font_builder(component_dir: Path):
    os.environ.setdefault("npm_config_registry", "https://registry.npmmirror.com")
    script = component_dir / "scripts" / "build.py"
    spec = importlib.util.spec_from_file_location("xiaozhi_font_builder", script)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)

    # The component's wrapper invokes "npm" directly; Windows needs npm.cmd.
    original_run = module.run

    def run(command, cwd=None):
        if command and command[0] == "npm":
            command = ["npm.cmd", *command[1:]]
        original_run(command, cwd)

    module.run = run
    return module


def build_gbk_charset(font_path: Path, builder) -> tuple[set[int], set[int], set[int]]:
    gbk: set[int] = set()
    for lead in range(0x81, 0xFF):
        for trail in [*range(0x40, 0x7F), *range(0x80, 0xFF)]:
            try:
                text = bytes((lead, trail)).decode("gbk")
            except UnicodeDecodeError:
                continue
            if len(text) == 1:
                gbk.add(ord(text))

    # ASCII + Latin-1 + Latin Extended-A, plus the punctuation/symbol blocks
    # that appear in chat, notifications and normal prose.
    extra_ranges = [
        (0x20, 0x7E),
        (0xA0, 0xFF),
        (0x100, 0x17F),
        (0x300, 0x36F),
        (0x2000, 0x206F),
        (0x2070, 0x209F),
        (0x20A0, 0x20CF),
        (0x2100, 0x214F),
        (0x2150, 0x218F),
        (0x2190, 0x21FF),
        (0x2200, 0x22FF),
        (0x2300, 0x23FF),
        (0x2500, 0x257F),
        (0x2580, 0x259F),
        (0x25A0, 0x25FF),
        (0x2600, 0x26FF),
        (0x2700, 0x27BF),
        (0x3000, 0x303F),
        (0xFF00, 0xFFEF),
    ]
    extras = {
        codepoint
        for start, end in extra_ranges
        for codepoint in range(start, end + 1)
        if builder.valid_text_codepoint(codepoint)
    }

    font = TTFont(font_path, lazy=True)
    cmap = set(font.getBestCmap() or {})
    font.close()

    requested = gbk | extras
    missing = requested - cmap
    codepoints = requested & cmap
    return gbk, codepoints, missing


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--font", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument(
        "--component",
        type=Path,
        default=Path("managed_components/78__xiaozhi-fonts"),
        help="The xiaozhi-fonts component containing the CBIN converter wrapper.",
    )
    parser.add_argument("--size", type=int, default=20)
    parser.add_argument("--bpp", type=int, default=4)
    parser.add_argument("--name", default="font_noto_sans_gbk_20_4")
    args = parser.parse_args()

    builder = load_font_builder(args.component)
    gbk, codepoints, missing = build_gbk_charset(args.font, builder)
    cjk = sum(1 for codepoint in codepoints if 0x4E00 <= codepoint <= 0x9FFF)
    print(
        f"GBK={len(gbk)} selected={len(codepoints)} "
        f"CJK={cjk} non-CJK={len(codepoints) - cjk} missing={len(missing)}"
    )
    if missing:
        print(f"missing codepoints: {sorted(missing)[:20]}")

    args.output.parent.mkdir(parents=True, exist_ok=True)
    profile = {"name": f"{args.size}_{args.bpp}", "size": args.size, "bpp": args.bpp}
    builder.lv_font_conv(
        args.font,
        args.output,
        profile,
        codepoints,
        "cbin",
        args.name,
        builder.file_digest(args.font),
    )
    print(f"output={args.output} bytes={args.output.stat().st_size}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
