#!/usr/bin/env python3
"""Reproduce Lander's unchanged pat page and namespace neighbours against main.
python3 tests/canvas/check_1108_return.py --main MAIN --candidate build/litebird
Generated pages and browser/main/candidate answers stay under ignored build/.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def run(command, **kwargs):
    r = subprocess.run([str(x) for x in command], cwd=ROOT, text=True,
                       capture_output=True, timeout=240, **kwargs)
    assert r.returncode == 0, (command, r.stdout, r.stderr)
    assert 'time limit' not in r.stderr.lower(), r.stderr
    return r.stdout


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--main', type=Path, required=True)
    p.add_argument('--candidate', type=Path, required=True)
    args = p.parse_args()
    directory = ROOT / 'build/1108-return-trial'
    (directory / 'watch/pm').mkdir(parents=True, exist_ok=True)
    baseline = directory / 'watch/pm/litebird'
    baseline.unlink(missing_ok=True)
    baseline.symlink_to(args.main.resolve())
    shutil.copy2(ROOT / 'tests/canvas/gen_1108_lander_pat.py', directory / 'gen_pat.py')
    print(run(['python3', directory / 'gen_pat.py']).strip())
    shutil.copy2(directory / 'pat.html', directory / 'namespaces.html')
    shutil.copy2(ROOT / 'tests/canvas/1108-source-namespaces.js', directory / 'namespaces.js')
    env = dict(os.environ, WATCH_SANDBOX=str(ROOT), WATCH_STATE=str(directory / 'watch'),
               TRY_LOT=str(args.candidate.resolve()))
    for name, count in [('pat', 1985), ('namespaces', 721)]:
        page = directory / name
        print(run(['bash', 'tools/watch/try.sh', page], env=env).strip())
        answers = {}
        for suffix in ['chrome', 'main', 'lot']:
            text = page.with_suffix('.' + suffix).read_text()
            answers[suffix] = dict(line.split(' => ', 1) for line in text.splitlines() if ' => ' in line)
            assert len(answers[suffix]) == count, (name, suffix, len(answers[suffix]))
        reference, before, after = (answers[s] for s in ['chrome', 'main', 'lot'])
        assert reference.keys() == before.keys() == after.keys()
        lost = [key for key, value in reference.items() if before[key] == value and after[key] != value]
        assert not lost, lost
        if name == 'namespaces':
            assert after == reference


if __name__ == '__main__':
    main()
