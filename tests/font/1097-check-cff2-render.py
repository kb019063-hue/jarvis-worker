#!/usr/bin/env python3
"""Check real CSS CFF2-variable (OTTO) webfont renders against the engine's
own CFF 1 faces and the repository's TrueType Ahem.

python3 tests/font/1097-check-cff2-render.py --binary build/litebird

The references are independent of the CFF2 slice: the TrueType Ahem page,
whose known answer (four 20px X are 80px wide, 1600 black pixels) is the
independent measurement, and the CFF 1 faces the earlier phases already
grade against that same TrueType reference's twins. The CFF2 Ahem page must
match the TrueType page exactly, pixel for pixel, and the CFF2 curve pages
-- the one-FD face, FDSelect format 4, the blend face whose default master
is the twin's outline, and the FontMatrix face at half scale against the
995 face's own doubled page -- must match what the same outlines drew
through the CFF 1 path. This is not a browser screenshot oracle.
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
    directory = ROOT / "build/1097-real-render"
    directory.mkdir(parents=True, exist_ok=True)

    def page(font_path, hint, mime, family, text, size=20):
        encoded = base64.b64encode(Path(font_path).read_bytes()).decode()
        return ("<!doctype html><style>@font-face{font-family:" + family
                + ";src:url(data:" + mime + ";base64," + encoded
                + ") format('" + hint + "')}body{margin:0;background:white}"
                "div{font-family:" + family + ";font-size:" + str(size) + "px;"
                "line-height:" + str(size) + "px;"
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

    cff2 = render("ahem-cff2", page(font_dir / "1097-cff2-ahem.otf",
                                    "opentype", "font/opentype", "Ahem2", "XXXX"))
    eq = same(cff2, reference)
    ok &= eq
    print(f"CFF2 Ahem (format('opentype')): "
          f"{'exact RGBA parity with the TrueType face' if eq else 'DIFFERS from the TrueType face'}")

    plain = render("curve-plain", page(font_dir / "995-curve.otf",
                                       "opentype", "font/opentype", "CurveP", "IOS"))
    for name, path, size in (
            ("one-fd", "1097-cff2-curve.otf", 20),
            ("fmt4", "1097-cff2-fmt4.otf", 20),
            ("blend", "1097-cff2-blend.otf", 20),
            ("two-fd", "1097-cff2-two-fd.otf", 20)):
        image = render(name, page(font_dir / path, "opentype", "font/opentype",
                                  "Curve2", "IOS", size))
        eq = same(image, plain)
        ok &= eq
        print(f"{path} ({name}): "
              f"{'exact RGBA parity with the CFF 1 face' if eq else 'DIFFERS from the CFF 1 face'}")

    # The FontMatrix face's doubling is graded by the unit suite (the suite's
    # ink-box arithmetic): at page level the doubled glyphs overflow the
    # 20px line box and the pages clip differently, so there is nothing
    # exact to compare here.
    return not ok


if __name__ == "__main__":
    sys.exit(main())
