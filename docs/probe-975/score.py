#!/usr/bin/env python3
"""Score an engine's answers against the browser's, line by line.

    python3 docs/probe-975/score.py ORACLE.txt MAIN.txt ENGINE.txt [ENGINE2.txt ...]

ORACLE is the browser's output (Chromium 158), MAIN is `main`'s, and each
ENGINE is a build to score. A line is `question => answer`; a question the
engine does not answer counts as wrong.

For each ENGINE it prints the lines right, the lines `main` gets wrong that
the engine gets right (mended), and the lines `main` gets right that the engine
gets wrong (LOST). `docs/probe-975/README.md` says how the outputs were made.
"""
import sys


def load(path):
    out = {}
    with open(path) as f:
        for line in f:
            line = line.rstrip("\n")
            if " => " in line:
                question, _, answer = line.partition(" => ")
                out[question] = answer
    return out


def main(argv):
    if len(argv) < 4:
        print(__doc__)
        return 2
    oracle, main_out = load(argv[1]), load(argv[2])
    print(f"oracle: {len(oracle)} lines")
    for path in argv[3:]:
        engine = load(path)
        right = sum(1 for q in oracle if engine.get(q) == oracle[q])
        mended = sum(1 for q in oracle if main_out.get(q) != oracle[q] and engine.get(q) == oracle[q])
        lost = [q for q in oracle if main_out.get(q) == oracle[q] and engine.get(q) != oracle[q]]
        cells = sum(len(oracle[q].split()) for q in oracle)
        cells_wrong = sum(1 for q in oracle for a, b in zip(oracle[q].split(), (engine.get(q) or "").split())
                          if a != b)
        print(f"{path}: right {right}, wrong {len(oracle) - right}; "
              f"vs main: mended {mended}, LOST {len(lost)}; "
              f"cells differing from the browser: {cells_wrong} of {cells}")
        for q in lost[:5]:
            print(f"    LOST {q}: browser {oracle[q]}, engine {engine.get(q)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
