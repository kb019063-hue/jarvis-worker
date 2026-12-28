#!/usr/bin/env python3
"""Check real CSS CID-keyed CFF (OTTO) webfont renders against the engine's
own name-keyed faces and the repository's TrueType Ahem.

python3 tests/font/1042-check-cid-render.py --binary build/litebird

The references are independent of the CID slice: the TrueType Ahem page,
whose known answer (four 20px X are 80px wide, 1600 black pixels) is the
independent measurement, and the name-keyed 995 curve face, which the 995
check already grades against that same TrueType reference's twin. The
CID-keyed Ahem page must match the TrueType page exactly, pixel for pixel,
and the CID curve pages (FDSelect format 3 with per-FD local subroutines,
and the WOFF 1 and WOFF 2 containers) must match the name-keyed face's page
exactly. This is not a browser screenshot oracle.
"""
import argparse
import base64
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/conformance"))
from render_check import read_png


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", default="build/litebird")
    args = parser.parse_args()
    binary = str(Path(args.binary).resolve())
    directory = ROOT / "build/1042-real-render"
    directory.mkdir(parents=True, exist_ok=True)

    def page(font_path, hint, mime, family, text):
        encoded = base64.b64encode(Path(font_path).read_bytes()).decode()
        return ("<!doctype html><style>@font-face{font-family:" + family
                + ";src:url(data:" + mime + ";base64," + encoded
                + ") format('" + hint + "')}body{margin:0;background:white}"
                "div{font-family:" + family + ";font-size:20px;line-height:20px;"
                "color:black}</style><div>" + text + "</div>")

    def render(name, html):
        html_path = directory / (name + ".html")
        png_path = directory / (name + ".png")
        html_path.write_text(html)
        result = subprocess.run([binary, "--render-png", str(png_path), str(html_path)],
                                capture_output=True, timeout=30)
        if result.returncode:
            raise RuntimeError(result.stderr.decode(errors="replace"))
        return read_png(png_path)

    def same(a, b):
        return (a.width, a.height, a.pixels) == (b.width, b.height, b.pixels)

    font_dir = ROOT / "tests/font"
    ok = True

    reference = render("ahem-ttf", page(font_dir / "652-ahem-decoded.ttf",
                                        "truetype", "font/ttf", "AhemT", "XXXX"))
    black = [(x, y) for y in range(reference.height) for x in range(reference.width)
             if reference.at(x, y) == (0, 0, 0, 255)]
    width = max(x for x, _ in black) - min(x for x, _ in black) + 1
    area = len(black)
    ok &= width == 80 and area == 1600
    print(f"TrueType Ahem four 20px X: width={width}, black area={area}; expected 80 / 1600")

    cid = render("ahem-cid", page(font_dir / "1042-cid-ahem.otf",
                                  "opentype", "font/opentype", "AhemC", "XXXX"))
    eq = same(cid, reference)
    ok &= eq
    print(f"CID-keyed Ahem (format('opentype')): "
          f"{'exact RGBA parity with the TrueType face' if eq else 'DIFFERS from the TrueType face'}")

    plain = render("curve-plain", page(font_dir / "995-curve.otf",
                                       "opentype", "font/opentype", "CurveP", "IOS"))
    for name, path, hint, mime in (
            ("two-fd", "1042-cid-two-fd.otf", "opentype", "font/opentype"),
            ("woff", "1042-cid-curve.woff", "woff", "font/woff"),
            ("woff2", "1042-cid-curve.woff2", "woff2", "font/woff2")):
        image = render(name, page(font_dir / path, hint, mime, "CurveC", "IOS"))
        eq = same(image, plain)
        ok &= eq
        print(f"{path} ({name}): "
              f"{'exact RGBA parity with the name-keyed face' if eq else 'DIFFERS from the name-keyed face'}")
    return not ok


if __name__ == "__main__":
    sys.exit(main())
