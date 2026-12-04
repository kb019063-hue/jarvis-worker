#!/usr/bin/env python3
"""Run the frozen H3 input steps alone: H3_CAPTURE_DIR OUTPUT_DIR DRIVER."""
import json
from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
root, out, driver = map(Path, sys.argv[1:])
manifest = json.loads((here/'manifest.json').read_text())
page = next(p for p in manifest['pages'] if p['id'] == 'H3')
if (root/'.revision').read_text() != page['sha']:
    raise SystemExit('wrong H3 revision')
steps = json.loads((here/'steps.json').read_text())['H3']
helper = (here/'observe.js').read_text().replace('\n', ' ')
commands, expected = [], []
for op, arg, *rest in steps:
    if op == 'read':
        commands.append(f'read\t(()=>{{{helper}return String({rest[0]})}})()')
        expected.append((arg, rest[1]))
    else:
        commands.append(op + '\t' + arg)
out.mkdir(parents=True, exist_ok=True)
result = subprocess.run([str(driver.resolve()), str(root.resolve()), page['path'], str((out/'H3-lite-').resolve())],
                        input='\n'.join(commands)+'\n', text=True, capture_output=True,
                        timeout=manifest['native_wall_seconds'])
log = result.stdout + result.stderr
(out/'H3.log').write_text(log)
reads = [line[5:] for line in result.stdout.splitlines() if line.startswith('READ\t')]
if (result.returncode or len(reads) != len(expected) or 'END' not in result.stdout.splitlines()
        or any(line.startswith('BLOCKED\t') for line in result.stdout.splitlines())):
    raise SystemExit('H3 failed or incomplete; see H3.log')
for got, (label, want) in zip(reads, expected):
    if got != want:
        raise SystemExit(f'{label}: got {got!r}, expected {want!r}')
for stage in ('before','open','after'):
    if not (out/f'H3-lite-{stage}.png').is_file():
        raise SystemExit(f'missing {stage} frame')
print(f'H3 interaction: {len(expected)}/{len(expected)} observations pass; frames in {out}')
