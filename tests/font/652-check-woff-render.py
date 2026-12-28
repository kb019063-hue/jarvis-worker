#!/usr/bin/env python3
"""Check real CSS WOFF renders against independent Ahem metrics and SFNT bytes.

python3 tests/font/652-check-woff-render.py --binary build/litebird
python3 tests/font/652-check-woff-render.py --binary build/litebird-before-652

The base must fail: a WOFF-only face used to be skipped. This is not a browser
screenshot oracle. The checked-in fontTools SFNT is the independent container
oracle, and Ahem's known one-em black X supplies an independent area/width.
"""
import argparse
import base64
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/conformance"))
from render_check import read_png


def page(data, hint):
    encoded = base64.b64encode(data).decode()
    return ("<!doctype html><style>@font-face{font-family:Woff652;src:"
            f"url(data:font/woff;base64,{encoded}) format('{hint}')}}"
            "body{margin:0;background:white}div{font-family:Woff652;"
            "font-size:20px;line-height:20px;color:black}</style><div>XXXX</div>")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", default="build/litebird")
    args = parser.parse_args()
    binary = str(Path(args.binary).resolve())
    directory = ROOT / "build/652-real-render"
    directory.mkdir(parents=True, exist_ok=True)
    images = {}
    for name, hint in [("652-ahem-decoded.ttf", "truetype"),
                       ("652-ahem.woff", "woff"), ("652-ahem-raw.woff", "woff")]:
        html = directory / (name + ".html")
        png = directory / (name + ".png")
        html.write_text(page((ROOT / "tests/font" / name).read_bytes(), hint))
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
    ok = width == 80 and area == 1600
    print(f"SFNT Ahem four 20px X: width={width}, black area={area}; expected 80 / 1600")
    for name, image in images.items():
        equal = (image.width, image.height, image.pixels) == (reference.width, reference.height, reference.pixels)
        ok &= equal
        print(f"{name}: {'exact RGBA parity' if equal else 'DIFFERS from independent SFNT'}")
    return not ok


if __name__ == "__main__":
    raise SystemExit(main())
