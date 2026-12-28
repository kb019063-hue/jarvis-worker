#!/usr/bin/env python3
"""Link the plain-build CLI fixture host, without changing production options.

Run after make all. Build a before host before modifying the engine; preserve
that executable separately. Not a sanitizer runner: use canonical asan-suite.
"""
import argparse
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--output',default='build/796-cli')
p.add_argument('--engine-root',type=Path,default=ROOT,help='built engine source tree (default: this checkout)')
args=p.parse_args()
engine=args.engine_root.resolve()
include='-I'+str(engine/'include')
subprocess.run(['g++','-std=c++20','-O2',include,'-Dmain=litebird_cli_main','-c',str(engine/'src/main.cpp'),'-o','build/796-cli-main.o'],cwd=ROOT,check=True)
objects=sorted(str(path) for path in (engine/'build').glob('*/*.o'))
if not objects: p.error('--engine-root has no built engine objects; run make all there first')
subprocess.run(['g++','-std=c++20','-O2',include,'tests/font/796-cli-fixture.cpp','build/796-cli-main.o',*objects,'-o',args.output],cwd=ROOT,check=True)
