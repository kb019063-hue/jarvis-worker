#!/usr/bin/env python3
"""Compare the rejected sidebearing candidate against exact Chromium glyph masks.

Build the engine and install fonttools, freetype-py, Pillow and the pinned
Chromium 131 setup documented in the H3 finding first. Uses build/ only.
"""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

from PIL import Image
from fontTools.ttLib import TTFont
from glyph_coverage_oracle import pixels
from glyph_matrix_compare import CHARS

ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / 'build'
H = ROOT / 'tools/real_pages/holdout-01'
FONT = Path('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf')
CASES = [('U', 0x0EB1, 13), ('p', 0x20D0, 13), ('p', 0x20D0, 16),
         ('d', 0x2422, 13), ('d', 0x2422, 16)]


def run(*args, **kwargs):
    return subprocess.run(list(map(str, args)), cwd=ROOT, check=True, **kwargs)


def main():
    scratch = BUILD / 'sidebearing-candidate'
    for rel in ('src/render/FontRenderer.cpp', 'include/litebird/render/FontRenderer.hpp'):
        target = scratch / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / rel, target)
    run('git', 'apply', '--directory=build/sidebearing-candidate', H / 'rejected_simple_sidebearing.patch')
    objects = sorted(p for p in BUILD.glob('*/*.o') if p.name not in ('FontRenderer.o', 'test_suite.o'))
    if not (BUILD / 'render/FontRenderer.o').exists() or not objects:
        raise ValueError('build engine first')
    obj = scratch / 'FontRenderer.o'
    run('g++', '-std=c++20', '-O2', '-I' + str(scratch / 'include'), '-Iinclude',
        '-c', scratch / 'src/render/FontRenderer.cpp', '-o', obj)
    for name, font_obj, include in [('main', BUILD / 'render/FontRenderer.o', ROOT / 'include'),
                                    ('candidate', obj, scratch / 'include')]:
        run('g++', '-std=c++20', '-I' + str(include), '-Iinclude', H / 'glyph_coverage_probe.cpp',
            font_obj, *objects, '-o', scratch / name)

    digest = hashlib.sha256(FONT.read_bytes()).hexdigest()
    if digest != 'abdc775b21b1bc470d50c97e790d276f2054b7504e56e5bd3e64f48d68582322':
        raise ValueError(f'unexpected DejaVu font bytes: {digest}')
    # Remap three label characters to the three real glyphs without altering
    # the glyph outlines/metrics; the existing Chromium matrix can render them.
    font = TTFont(str(FONT))
    cmap = font.getBestCmap()
    names = [cmap[0x0EB1], cmap[0x20D0], cmap[0x2422]]
    for table in font['cmap'].tables:
        if table.isUnicode():
            for char, glyph in zip('Upd', names):
                table.cmap[ord(char)] = glyph
    alias_font = scratch / 'dejavu-remapped.ttf'
    font.save(str(alias_font))
    env = dict(os.environ)
    env['NODE_PATH'] = str(BUILD / 'holdout/node/node_modules')
    env['LD_LIBRARY_PATH'] = str(BUILD / 'holdout/runtime/lib')
    screenshot = scratch / 'chromium.png'
    capture = run('node', H / 'glyph_matrix_reference.cjs', alias_font, screenshot,
                  env=env, text=True, capture_output=True)
    metadata = json.loads(capture.stdout)
    if metadata['version'] != 'HeadlessChrome/131.0.6778.0':
        raise ValueError(f'unexpected browser: {metadata["version"]}')
    if not any(f.get('isCustomFont') and f.get('postScriptName') == 'DejaVuSans'
               for f in metadata['span_fonts']):
        raise ValueError('companion span did not use the embedded DejaVu font')
    print(f'font sha256={digest}; {metadata["version"]}', flush=True)
    image = Image.open(screenshot).convert('RGBA')
    if image.size != (576, 720):
        raise ValueError('unexpected matrix dimensions')
    any_lost = False
    for char, cp, size in CASES:
        row = CHARS.index(char) * 12 + (0 if size == 13 else 8)
        left, top = (row % 12) * 48, (row // 12) * 48
        chrome = {}
        for y in range(48):
            for x in range(48):
                r, g, b, a = image.getpixel((left + x, top + y))
                if r != g or g != b or a != 255:
                    raise ValueError('expected opaque grayscale')
                if r != 255:
                    chrome[(x - 8, y - 32)] = 255 - r
        masks = []
        for exe in ('main', 'candidate'):
            result = subprocess.check_output([str(scratch / exe), str(FONT), str(size), f'{cp:x}'], text=True)
            entry = json.loads(result)[0]
            masks.append(pixels(entry['x'], entry['y'], entry['width'], entry['height'], entry['coverage']))
        before, after = masks
        keys = chrome.keys() | before.keys() | after.keys()
        if any(not (-8 <= x < 40 and -32 <= y < 16) for x, y in keys):
            raise ValueError('glyph ink exceeds Chromium tile')
        main_diff = sum(chrome.get(k, 0) != before.get(k, 0) for k in keys)
        new_diff = sum(chrome.get(k, 0) != after.get(k, 0) for k in keys)
        mended = sum(chrome.get(k, 0) != before.get(k, 0) and chrome.get(k, 0) == after.get(k, 0) for k in keys)
        lost = sum(chrome.get(k, 0) == before.get(k, 0) and chrome.get(k, 0) != after.get(k, 0) for k in keys)
        print(f'U+{cp:04X} {size}px: main={main_diff} candidate={new_diff} mended={mended} LOST={lost}', flush=True)
        any_lost |= lost != 0
    return int(any_lost)


if __name__ == '__main__':
    sys.exit(main())
