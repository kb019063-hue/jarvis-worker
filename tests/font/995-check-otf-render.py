#!/usr/bin/env python3
"""Check real CSS CFF (OTTO) webfont renders against independent Ahem metrics.

python3 tests/font/995-check-otf-render.py --binary build/litebird

The base must fail: an OTTO face used to be refused at load. This is not a
browser screenshot oracle. The reference page is the repository's own TrueType
Ahem, whose known answer (four 20px X are 80px wide, 1600 black pixels) is the
independent measurement, and Ahem is all straight lines, so the CFF charstrings
carry the identical geometry: each OTTO page must match the TrueType page
exactly, pixel for pixel.
"""
import argparse
import base64
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/conformance"))
from render_check import read_png


def page(data, hint, mime):
    encoded = base64.b64encode(data).decode()
    return ("<!doctype html><style>@font-face{font-family:Otf995;src:"
            f"url(data:{mime};base64,{encoded}) format('{hint}')}}"
            "body{margin:0;background:white}div{font-family:Otf995;"
            "font-size:20px;line-height:20px;color:black}</style><div>XXXX</div>")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", default="build/litebird")
    args = parser.parse_args()
    binary = str(Path(args.binary).resolve())
    directory = ROOT / "build/995-real-render"
    directory.mkdir(parents=True, exist_ok=True)
    cases = [
        ("652-ahem-decoded.ttf", "truetype", "font/ttf"),
        ("995-ahem.otf", "opentype", "font/opentype"),
        ("995-ahem.woff", "woff", "font/woff"),
        ("995-ahem.woff2", "woff2", "font/woff2"),
    ]
    images = {}
    ok = True
    for name, hint, mime in cases:
        html = directory / (name + ".html")
        png = directory / (name + ".png")
        html.write_text(page((ROOT / "tests/font" / name).read_bytes(), hint, mime))
        result = subprocess.run([binary, "--render-png", str(png), str(html)],
                                capture_output=True, timeout=30)
        if result.returncode:
            raise RuntimeError(result.stderr.decode(errors="replace"))
        images[name] = read_png(png)
    reference = images["652-ahem-decoded.ttf"]
    black = [(x, y) for y in range(reference.height) for x in range(reference.width)
             if reference.at(x, y) == (0, 0, 0, 255)]
    width = max(x for x, _ in black) - min(x for x, _ in black) + 1
    area = len(black)
    ok &= width == 80 and area == 1600
    print(f"TrueType Ahem four 20px X: width={width}, black area={area}; expected 80 / 1600")
    for name, hint, _mime in cases[1:]:
        image = images[name]
        equal = (image.width, image.height, image.pixels) == (reference.width, reference.height, reference.pixels)
        ok &= equal
        print(f"{name} (format('{hint}')): {'exact RGBA parity with the TrueType face' if equal else 'DIFFERS from the TrueType face'}")
    return not ok


if __name__ == "__main__":
    sys.exit(main())
