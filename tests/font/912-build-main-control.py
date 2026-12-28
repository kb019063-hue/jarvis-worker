#!/usr/bin/env python3
"""Build same-main controls after a refresh, replacing only FontRenderer.o.

Run make all and 912-build-cli-fixture.py first. This rejects any executable
source/header difference beyond FontRenderer.cpp, so all other built objects
are also main's. It never alters the checkout or uses a second git branch.
"""
import argparse
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--main-ref', required=True, help='pinned main commit to compare')
args = p.parse_args()
changed = subprocess.check_output(['git', 'diff', '--name-only', args.main_ref, '--', 'src', 'include'], cwd=ROOT, text=True).splitlines()
if changed != ['src/render/FontRenderer.cpp']:
    p.error('requires only FontRenderer.cpp to differ in executable sources/headers')
subprocess.run(['make', '-q', 'all'], cwd=ROOT, check=True)
source = ROOT / 'build/912-refresh-main-FontRenderer.cpp'
source.write_bytes(subprocess.check_output(['git', 'show', args.main_ref + ':src/render/FontRenderer.cpp'], cwd=ROOT))
flags = ['g++', '-std=c++20', '-O2', '-Wall', '-Wextra', '-Iinclude']
obj = 'build/912-refresh-main-FontRenderer.o'
subprocess.run(flags + ['-c', str(source), '-o', obj], cwd=ROOT, check=True)
engine = subprocess.check_output(['make', '--no-print-directory', '-s', '--eval=print-objs:;@echo $(OBJS)', 'print-objs'], cwd=ROOT, text=True).split()
engine = [obj if f == 'build/render/FontRenderer.o' else f for f in engine]
subprocess.run(flags + engine + ['build/main.o', '-o', 'build/litebird-main-refresh-912'], cwd=ROOT, check=True)
objects = sorted(str(f.relative_to(ROOT)) for f in (ROOT / 'build').glob('*/*.o') if f.name != 'FontRenderer.o') + [obj]
subprocess.run(flags + ['tests/font/912-cli-fixture.cpp', 'build/912-cli-main.o', *objects, '-o', 'build/912-cli-main-refresh'], cwd=ROOT, check=True)
