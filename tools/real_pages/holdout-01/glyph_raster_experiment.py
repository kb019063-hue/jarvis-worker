#!/usr/bin/env python3
"""Make diagnostic-only rasterizer variants in build/, without editing the engine.

Run after `make -j2 all`, then compare the JSON with glyph_coverage_oracle.py.
The output is experimental evidence, not a candidate renderer or an H3 gate.
"""
import argparse
import json
import pathlib
import subprocess

import freetype
from glyph_coverage_oracle import pixels, reference

ROOT = pathlib.Path(__file__).resolve().parents[3]
SOURCE = ROOT / 'src/render/FontRenderer.cpp'
PROBE = ROOT / 'tools/real_pages/holdout-01/glyph_coverage_probe.cpp'
BUILD = ROOT / 'build'
GLYPHS = '55 70 64 61 74 65 43 6e 63 6c 6f 66 69 72 6d'.split()
VARIANTS = {'sub16': (16, '0.03f'), 'sub64': (64, '0.03f'),
            'flat': (4, '0.0001f'), 'both': (64, '0.0001f')}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('font', type=pathlib.Path)
    args = parser.parse_args()
    source = SOURCE.read_text()
    sub = 'constexpr int kSubY = 4;'
    flat = '(dx * dx + dy * dy) <= 0.03f'
    if source.count(sub) != 1 or source.count(flat) != 1:
        parser.error('engine source does not match the expected experiment anchors')
    objects = sorted(p for p in BUILD.glob('*/*.o') if p != BUILD / 'render/FontRenderer.o')
    if not objects or not (BUILD / 'render/FontRenderer.o').exists():
        parser.error('build the engine first with make -j2 all')
    baseline = BUILD / 'glyph-experiment-baseline'
    subprocess.run(['g++', '-std=c++20', '-Iinclude', str(PROBE),
                    str(BUILD / 'render/FontRenderer.o'), *map(str, objects),
                    '-o', str(baseline)], cwd=ROOT, check=True)
    for size in (13, 16):
        target = BUILD / f'glyph-experiment-baseline-{size}.json'
        with target.open('w') as output:
            subprocess.run([str(baseline), str(args.font.resolve()), str(size), *GLYPHS],
                           cwd=ROOT, stdout=output, check=True)
    for variant, (samples, tolerance) in VARIANTS.items():
        text = source.replace(sub, f'constexpr int kSubY = {samples};')
        text = text.replace(flat, f'(dx * dx + dy * dy) <= {tolerance}')
        cpp = BUILD / f'glyph-experiment-{variant}.cpp'
        obj = cpp.with_suffix('.o')
        executable = BUILD / f'glyph-experiment-{variant}'
        cpp.write_text(text)
        subprocess.run(['g++', '-std=c++20', '-O2', '-Iinclude', '-c', str(cpp), '-o', str(obj)], cwd=ROOT, check=True)
        subprocess.run(['g++', '-std=c++20', '-Iinclude', str(PROBE), str(obj),
                        *map(str, objects), '-o', str(executable)], cwd=ROOT, check=True)
        for size in (13, 16):
            target = BUILD / f'glyph-experiment-{variant}-{size}.json'
            with target.open('w') as output:
                subprocess.run([str(executable), str(args.font.resolve()), str(size), *GLYPHS],
                               cwd=ROOT, stdout=output, check=True)
            print(target.relative_to(ROOT), flush=True)

    face = freetype.Face(str(args.font.resolve()))
    for size in (13, 16):
        def load(name):
            return json.loads((BUILD / f'glyph-experiment-{name}-{size}.json').read_text())

        def mask(entry):
            return pixels(entry['x'], entry['y'], entry['width'], entry['height'], entry['coverage'])

        baseline_rows = load('baseline')
        for name in ('baseline', *VARIANTS):
            rows = load(name)
            if len(rows) != len(GLYPHS) or len(baseline_rows) != len(GLYPHS):
                raise ValueError('unexpected glyph count')
            ink = different = at_least_four = maximum = mended = lost = 0
            for entry, old in zip(rows, baseline_rows):
                if (entry['codepoint'], entry['glyph'], entry['size']) != (old['codepoint'], old['glyph'], old['size']):
                    raise ValueError('variant glyph identity changed')
                gid, ref = reference(face, entry['codepoint'], size)
                if gid != entry['glyph']:
                    raise ValueError('engine and FreeType glyph mappings differ')
                actual, before = mask(entry), mask(old)
                for point in ref.keys() | actual.keys() | before.keys():
                    r, a, b = ref.get(point, 0), actual.get(point, 0), before.get(point, 0)
                    ink += bool(r or a)
                    different += r != a
                    at_least_four += abs(r - a) >= 4
                    maximum = max(maximum, abs(r - a))
                    mended += r != b and r == a
                    lost += r == b and r != a
            print(f'{size}px {name}: ink={ink} different={different} >=4={at_least_four} '
                  f'max={maximum} mended={mended} lost={lost}')


if __name__ == '__main__':
    main()
