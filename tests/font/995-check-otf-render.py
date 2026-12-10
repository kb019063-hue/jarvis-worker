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


def page(data, hint, mime, text="XXXX"):
    encoded = base64.b64encode(data).decode()
    return ("<!doctype html><style>@font-face{font-family:Otf995;src:"
            f"url(data:{mime};base64,{encoded}) format('{hint}')}}"
            "body{margin:0;background:white}div{font-family:Otf995;"
            "font-size:20px;line-height:20px;color:black}</style>"
            f"<div>{text}</div>")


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

    # The hint door: `otf` and `ttf` are not CSS Fonts 4 keywords and no
    # browser accepts them, so a source that carries one is skipped without
    # being fetched and the page paints the fallback. Phase 995 initially
    # made those sources loadable (55 lost answers in the landing session's
    # face tour); the admissions are gone and these cases pin the door.
    def render(name, html):
        html_path = directory / (name + ".html")
        png_path = directory / (name + ".png")
        html_path.write_text(html)
        result = subprocess.run([binary, "--render-png", str(png_path), str(html_path)],
                                capture_output=True, timeout=30)
        if result.returncode:
            raise RuntimeError(result.stderr.decode(errors="replace"))
        return read_png(png_path)

    def ink_size(image):
        pts = [(x, y) for y in range(image.height) for x in range(image.width)
               if image.at(x, y) == (0, 0, 0, 255)]
        if not pts:
            return (0, 0)
        return (max(x for x, _ in pts) - min(x for x, _ in pts) + 1, len(pts))

    fallback = render("995-hint-door-fallback", page(b"", "opentype", "font/opentype"))
    for name, hint, mime in (("995-ahem.otf", "otf", "font/opentype"),
                             ("652-ahem-decoded.ttf", "ttf", "font/ttf")):
        image = render(name + ".door", page((ROOT / "tests/font" / name).read_bytes(), hint, mime))
        skipped = (image.width, image.height, image.pixels) == (fallback.width, fallback.height, fallback.pixels)
        ok &= skipped
        print(f"{name} (format('{hint}')): {'skipped, fallback painted (no browser knows this hint)' if skipped else 'LOADED -- the hint door leaks'}")

    # A source list falls through the skipped hint to the next source: CFF
    # Ahem behind format('otf'), then the curve face behind format('truetype')
    # -- the browser picks the second, so the engine must too.
    def two_source_page(first, second):
        enc1 = base64.b64encode((ROOT / "tests/font" / first[0]).read_bytes()).decode()
        enc2 = base64.b64encode((ROOT / "tests/font" / second[0]).read_bytes()).decode()
        return ("<!doctype html><style>@font-face{font-family:Otf995;src:"
                f"url(data:{first[2]};base64,{enc1}) format('{first[1]}'),"
                f"url(data:{second[2]};base64,{enc2}) format('{second[1]}')}}"
                "body{margin:0;background:white}div{font-family:Otf995;"
                "font-size:20px;line-height:20px;color:black}</style><div>IIII</div>")

    # IIII: the curve face owns 'I', so this grades the loaded face and not
    # the per-glyph system fallback a missing codepoint would ask for.
    curve_single = render("995-curve-ttf-single", page(
        (ROOT / "tests/font/995-curve.ttf").read_bytes(), "truetype", "font/ttf",
        text="IIII"))
    fell_through = render("995-hint-fallthrough", two_source_page(
        ("995-ahem.otf", "otf", "font/opentype"),
        ("995-curve.ttf", "truetype", "font/ttf")))
    through = (fell_through.width, fell_through.height, fell_through.pixels) == \
              (curve_single.width, curve_single.height, curve_single.pixels)
    ok &= through
    print(f"source list otf->truetype: {'fell through to the TrueType source, as the browser does' if through else 'did not fall through'}")
    return not ok


if __name__ == "__main__":
    sys.exit(main())
