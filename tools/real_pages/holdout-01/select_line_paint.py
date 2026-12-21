#!/usr/bin/env python3
"""Read label text-command top positions relative to the engine's line controls.

DrawText y is an inline-box top, not an absolute font baseline. This does not
compare pixels or measure Chromium's paint.
"""
import re
import subprocess
import sys
from pathlib import Path

PAGE = Path(__file__).with_name('select_line_probe.html')
ROWS = tuple(f'{case}-{kind}' for case in ('default', 'margin', 'align', 'both', 'text')
             for kind in ('control', 'marker'))
BOX = re.compile(r'^\s*BlockBox #([\w-]+) \[x=([-\d.]+) y=([-\d.]+) w=([-\d.]+) h=([-\d.]+)\]')
TEXT = re.compile(r'^\s*DrawText: \(([-\d.]+), ([-\d.]+)\) "Favorite" Color: #([0-9a-fA-F]{6})$')


def positions(layout, paint):
    boxes = {}
    for line in layout.splitlines():
        m = BOX.match(line)
        if m and m[1] in ROWS:
            if m[1] in boxes:
                raise ValueError('duplicate paragraph: ' + m[1])
            boxes[m[1]] = tuple(float(x) for x in m.groups()[1:])
    if set(boxes) != set(ROWS):
        raise ValueError('missing paragraph(s)')
    texts = [m for line in paint.splitlines() if (m := TEXT.match(line))]
    if len(texts) != len(ROWS):
        raise ValueError(f'expected {len(ROWS)} label commands, got {len(texts)}')
    result = {}
    for row, text in zip(ROWS, texts):
        x, y, w, h = boxes[row]
        tx, ty = float(text[1]), float(text[2])
        if text[3].lower() != '222222' or tx != x or not (y <= ty < y + h):
            raise ValueError(f'unexpected label command for {row}')
        result[row] = ty - y
    return result


def main():
    if len(sys.argv) != 2:
        print(f'usage: {sys.argv[0]} ENGINE', file=sys.stderr)
        return 2
    try:
        def dump(option):
            return subprocess.run([sys.argv[1], option, str(PAGE)], check=True, capture_output=True,
                                  text=True, timeout=60).stdout
        result = positions(dump('--dump-layout'), dump('--dump-paint'))
        for row, y in result.items():
            print(f'{row}: text command top is {y:g}px below paragraph top')
        # Each marker must leave its corresponding text-command top unchanged.
        bad = any(result[f'{case}-control'] != result[f'{case}-marker']
                  for case in ('default', 'margin', 'align', 'both', 'text'))
        return int(bad)
    except (OSError, ValueError, subprocess.SubprocessError) as e:
        print(f'invalid paint observations: {e}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
