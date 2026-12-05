#!/usr/bin/env python3
"""Compare isolated button rows in exact RGBA: REFERENCE BASELINE CANDIDATE.

Exit nonzero if any row worsens; an improvement elsewhere does not hide a
regression. Row windows are deliberately disjoint and surround each button.
This is a narrow witness, not a full-frame equality or usability assertion.
"""
import json
from pathlib import Path
import sys
from pixel_diagnostic import compare

if len(sys.argv) != 4:
    raise SystemExit(__doc__)
reference, baseline, candidate = map(Path, sys.argv[1:])
regions = {f'row-{y}': [0, y-3, 150, y+26] for y in (10, 40, 70, 100, 130, 160, 190)}
before = compare(reference, baseline, regions)
after = compare(reference, candidate, regions)
if before['size'] != [800, 600] or after['size'] != [800, 600]:
    raise SystemExit('probe expects an 800 by 600 viewport')
rows = {name: {'before': before['regions'][name]['different_pixels'],
               'after': after['regions'][name]['different_pixels']}
        for name in regions}
result = {'rows': rows, 'outside_before': before['outside_region_union'],
          'outside_after': after['outside_region_union']}
print(json.dumps(result, indent=2))
if (after['outside_region_union'] > before['outside_region_union'] or
        any(row['after'] > row['before'] for row in rows.values())):
    raise SystemExit('probe regression')
