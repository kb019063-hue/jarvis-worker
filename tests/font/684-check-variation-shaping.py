#!/usr/bin/env python3
"""Exact six-field comparison to the independently generated HarfBuzz oracle."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--probe', default='build/shaping-probe')
    parser.add_argument('--live-harfbuzz', action='store_true')
    args = parser.parse_args()
    font = ROOT/'tests/font/684-variation.ttf'
    oracle = json.loads(font.with_name('684-variation-oracle.json').read_text())
    assert hashlib.sha256(font.read_bytes()).hexdigest() == oracle['font_sha256']
    if args.live_harfbuzz:
        import uharfbuzz as hb
        face = hb.Face(font.read_bytes())
        hfont = hb.Font(face)
        hfont.scale = (face.upem,face.upem)
        print('live HarfBuzz', hb.version_string())
    passed = 0
    for case in oracle['cases']:
        if args.live_harfbuzz:
            buf = hb.Buffer()
            buf.add_codepoints(case['codepoints'])
            buf.script,buf.direction,buf.language = case['script'],case['direction'],'und'
            hb.shape(hfont,buf)
            live = [[g.codepoint,p.x_advance,p.y_advance,p.x_offset,p.y_offset,g.cluster]
                    for g,p in zip(buf.glyph_infos,buf.glyph_positions)]
            assert live == case['rows'], ('stored oracle differs from live HarfBuzz',case['name'])
        result = subprocess.run([str(Path(args.probe).resolve()),str(font),case['direction'],
                                 *[f'{cp:X}' for cp in case['codepoints']]],capture_output=True,check=True,timeout=15)
        actual = json.loads(result.stdout)
        ok = actual == case['rows']
        passed += ok
        print(case['name'] + ': ' + ('PASS' if ok else f'FAIL expected={case["rows"]} actual={actual}'),flush=True)
    print(f'cmap14 exact HarfBuzz shaping: {passed}/{len(oracle["cases"])}',flush=True)
    return passed != len(oracle['cases'])


if __name__ == '__main__':
    raise SystemExit(main())
