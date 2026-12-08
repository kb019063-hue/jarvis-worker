#!/usr/bin/env python3
"""What a page of a trial answers in the reference browser, on main and with a pull request.

    tools/watch/compare.py NAME [GROUP...]

NAME.chrome is what tools/watch/chrome.sh printed, NAME.main what
`litebird --run-script` printed on main, NAME.lot (when it is there) the same
with the pull request. A line is `question => answer`; a GROUP is the
beginning of a question (a pull request's number, when one page asks for
several), and with none the whole page is one group. Of each group: how many
lines the browser gave, how many differ from it on main and with the pull
request, how many the pull request mended and how many it LOST, which are the
lines main has as the browser has them and the pull request has not. Then
every line that differs with it, LOST first.

It judges nothing but equality with the browser. A lost line is why a pull
request goes back; a line left is what a row is for.

    tools/watch/compare.py --self-test
"""
import os
import sys


def load(path):
    if not os.path.exists(path):
        return None
    lines = {}
    for line in open(path, errors="replace").read().splitlines():
        if " => " in line:
            question, answer = line.split(" => ", 1)
            lines[question] = answer
    return lines


def compare(chrome, main, lot, groups):
    """[(group, asked, differ on main, differ with it, mended, [lost], [left])], lot may be None."""
    out = []
    for group in groups or [""]:
        asked = [q for q in chrome if q.startswith(group)]
        on_main = [q for q in asked if main.get(q) != chrome[q]]
        if lot is None:
            out.append((group, len(asked), len(on_main), None, None, [], on_main))
            continue
        with_it = [q for q in asked if lot.get(q) != chrome[q]]
        lost = [q for q in with_it if q not in on_main]
        left = [q for q in with_it if q in on_main]
        out.append((group, len(asked), len(on_main), len(with_it), len(set(on_main) - set(with_it)), lost, left))
    return out


def report(name, chrome, main, lot, groups, width=170):
    text = []
    for group, asked, on_main, with_it, mended, lost, left in compare(chrome, main, lot, groups):
        label = group.strip() or os.path.basename(name)
        if lot is None:
            text.append("%s: %d lines; differ from the browser on main: %d" % (label, asked, on_main))
            shown = main
        else:
            text.append("%s: %d lines; differ from the browser: main %d, with it %d; mended %d, LOST %d"
                        % (label, asked, on_main, with_it, mended, len(lost)))
            shown = lot
        for kind, questions in (("LOST", lost), ("left", left)):
            for q in questions:
                text.append("   %s %s => %s" % (kind, q[:110], str(shown.get(q, "NO LINE"))[:width]))
                text.append("        the browser%s => %s" % (" " * max(0, min(110, len(q)) - 11), chrome[q][:width]))
                if kind == "LOST":
                    text.append("        main%s => %s" % (" " * max(0, min(110, len(q)) - 4), str(main.get(q))[:width]))
    return "\n".join(text)


def self_test():
    chrome = {"1 a": "x", "1 b": "y", "2 c": "z", "2 d": "w"}
    main = {"1 a": "x", "1 b": "no", "2 c": "no", "2 d": "w"}
    lot = {"1 a": "other", "1 b": "y", "2 c": "no"}
    got = compare(chrome, main, lot, ["1 ", "2 "])
    checks = [
        ("a line main has right and the pull request has not is lost", got[0][5] == ["1 a"]),
        ("a line the pull request has right and main has not is mended", got[0][4] == 1),
        ("a line the pull request does not print at all is lost, not skipped", got[1][5] == ["2 d"]),
        ("a line wrong in both is left, and not lost", got[1][6] == ["2 c"] and got[1][4] == 0),
        ("with no pull request, what differs on main is listed", compare(chrome, main, None, [])[0][2:] == (2, None, None, [], ["1 b", "2 c"])),
        ("the report says LOST and shows main's answer", "LOST 1" in report("n", chrome, main, lot, ["1 "]) and "main" in report("n", chrome, main, lot, ["1 "])),
    ]
    for what, ok in checks:
        print("  [%s] %s" % ("ok  " if ok else "FAIL", what))
    bad = sum(1 for _, ok in checks if not ok)
    print("%d/%d pass" % (len(checks) - bad, len(checks)))
    return 1 if bad else 0


def main_():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    if sys.argv[1] == "--self-test":
        sys.exit(self_test())
    name, groups = sys.argv[1], sys.argv[2:]
    chrome, main, lot = load(name + ".chrome"), load(name + ".main"), load(name + ".lot")
    if chrome is None or main is None:
        sys.exit("compare.py: %s.chrome and %s.main are both wanted (tools/watch/try.sh makes them)" % (name, name))
    if not chrome:
        sys.exit("compare.py: %s.chrome has no line `question => answer`: %s" % (name, open(name + ".chrome").read()[:200]))
    print(report(name, chrome, main, lot, groups))
    lost = sum(len(g[5]) for g in compare(chrome, main, lot, groups)) if lot is not None else 0
    sys.exit(2 if lost else 0)


if __name__ == "__main__":
    main_()
