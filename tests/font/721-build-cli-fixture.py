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
p.add_argument('--output',default='build/721-cli')
args=p.parse_args()
subprocess.run(['g++','-std=c++20','-O2','-Iinclude','-Dmain=litebird_cli_main','-c','src/main.cpp','-o','build/721-cli-main.o'],cwd=ROOT,check=True)
objects=sorted(str(path.relative_to(ROOT)) for path in (ROOT/'build').glob('*/*.o'))
subprocess.run(['g++','-std=c++20','-O2','-Iinclude','tests/font/721-cli-fixture.cpp','build/721-cli-main.o',*objects,'-o',args.output],cwd=ROOT,check=True)
