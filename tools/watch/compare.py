#!/usr/bin/env python3
"""What a page of a trial answers in the reference browser, on main and with a pull request.

    tools/watch/compare.py [--cases SEP] NAME [GROUP...]

NAME.chrome is what tools/watch/chrome.sh printed, NAME.main what
`litebird --run-script` printed on main, NAME.lot (when it is there) the same
with the pull request. A line is `question => answer`; a GROUP is the
beginning of a question (a pull request's number, when one page asks for
several), and with none the whole page is one group. Of each group: how many
lines the browser gave, how many differ from it on main and with the pull
request, how many the pull request mended and how many it LOST, which are the
lines main has as the browser has them and the pull request has not. Then
every line that differs with it, LOST first.

A pull request that breaks something main has right goes back (AGENTS.md,
"Working together"; the person, 8 December 2026), and what is counted for
that is the case: a whole answer, which may be many lines. `--cases SEP` says
how a page's lines make cases: the case of a line is its question up to the
last SEP (with `--cases ': '`, the 21 lines `T ul, all: revert: margin-left`,
`...: padding-left` and so on are the case `T ul, all: revert`). Then of each
group also: how many cases are as the browser has them on main and with the
pull request, and every case main has right and the pull request has not,
with the lines that are wrong in it. A lost line inside a case main already
had wrong is printed as `turned`: it is told to the agent, and it is no loss.
Without `--cases` every line is a case of its own.

**A case is one thing that is asked**: one rectangle, one picture, one
computed value, the 21 properties of one element under one rule. It is not
everything a page reads of an element. On 10 December 2026 the landing
session cut a page of 1,060 images into one case an image, twelve answers
each, one of them `naturalWidth`, which this engine never has: `main` had 3
of 1,061 cases right, so nothing could be lost by the case, and the answer
was "LOST 0 case(s); 100 line(s) turned" for a pull request (#1006) with
which a floated image is 0 high. Read by the line it was plain. So: every
`turned` line is read, and it is no loss only when its case is one thing
that `main` had wrong as a whole (a picture that shows another glyph); and
when `main` has fewer than one case in ten right, this says that the cases
are cut too wide and that the lines are what counts.

It judges nothing but equality with the browser, and the browser is not
followed where it is the one that deviates: that is for whoever reads the
lines to see and to say.

**Lines set apart: NAME.standard.** Where the standard and the reference
browser part, the standard may lead (the person, 11 December 2026: "we are
not copying chromium exactly so some part will differ. (Unless maybe it's
risky or it breaks how we test)"; docs/rules/landing.md, "Where the standard
leads", has the conditions and the list). That would break how this counts:
the feature itself reads as lost, for ever, and a later change back to the
browser's answer reads as mended. So a page may have a file NAME.standard:
one regular expression a line (`#` begins a remark), each from that list.
A question that one of them finds is set apart: it is counted neither as
lost nor as mended, whichever way it changes, and a line of its own says
how many there are and how many the pull request changes. Every other line
is counted as before. The patterns are printed, so that a note shows what
was set apart; a pattern that is not in the list of landing.md counts for
nothing with whoever reads the note.

Status 2 when a case is lost (a line, without `--cases`, and with it when
the cases are cut too wide and a line turned), 0 otherwise.

    tools/watch/compare.py --self-test
"""
import os
import re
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


def patterns(path):
    """The regular expressions of NAME.standard; [] when there is no such file."""
    if not os.path.exists(path):
        return []
    found = []
    for line in open(path, errors="replace").read().splitlines():
        line = line.strip()
        if line and not line.startswith("#"):
            found.append(re.compile(line))
    return found


def set_apart(chrome, found):
    """(the questions counted as before, the ones a pattern finds), both as dicts of the browser's answers."""
    apart = {q: a for q, a in chrome.items() if any(p.search(q) for p in found)}
    return {q: a for q, a in chrome.items() if q not in apart}, apart


def apart_line(name, apart, main, lot, found):
    """What is said of the lines set apart: how many, and how many the pull request changes."""
    text = ["%s: %d line(s) set apart by %s.standard, where the standard leads and not the browser (docs/rules/landing.md): "
            "counted neither as lost nor as mended" % (os.path.basename(name), len(apart), os.path.basename(name))]
    for p in found:
        text.append("   apart: %s" % p.pattern)
    differ_main = sum(1 for q in apart if main.get(q) != apart[q])
    if lot is None:
        text.append("   of them differ from the browser on main: %d" % differ_main)
    else:
        text.append("   of them differ from the browser: main %d, with it %d; the pull request changes %d"
                    % (differ_main, sum(1 for q in apart if lot.get(q) != apart[q]), sum(1 for q in apart if lot.get(q) != main.get(q))))
    return "\n".join(text)


def case_of(question, sep):
    if not sep or sep not in question:
        return question
    return question.rsplit(sep, 1)[0]


def compare(chrome, main, lot, groups, sep=None):
    """One dict a group. `lot` may be None: then only what differs on main is said."""
    out = []
    for group in groups or [""]:
        asked = [q for q in chrome if q.startswith(group)]
        on_main = [q for q in asked if main.get(q) != chrome[q]]
        cases = {}
        for q in asked:
            cases.setdefault(case_of(q, sep), []).append(q)
        right_main = [c for c, qs in cases.items() if not any(q in on_main for q in qs)]
        one = {"group": group, "asked": len(asked), "on_main": on_main, "cases": len(cases), "right_main": len(right_main)}
        if lot is not None:
            with_it = [q for q in asked if lot.get(q) != chrome[q]]
            lost_lines = [q for q in with_it if q not in on_main]
            right_lot = [c for c, qs in cases.items() if not any(q in with_it for q in qs)]
            lost_cases = [c for c in right_main if c not in right_lot]
            in_lost = {q for c in lost_cases for q in cases[c]}
            one.update(with_it=with_it, mended=len(set(on_main) - set(with_it)),
                       lost=[q for q in lost_lines if q in in_lost],          # lines of cases main has right
                       turned=[q for q in lost_lines if q not in in_lost],     # lines main has right in a case it has wrong
                       left=[q for q in with_it if q in on_main],
                       right_lot=len(right_lot), lost_cases=lost_cases)
        out.append(one)
    return out


def report(name, chrome, main, lot, groups, sep=None, width=170):
    text = []
    for one in compare(chrome, main, lot, groups, sep):
        label = one["group"].strip() or os.path.basename(name)
        if lot is None:
            text.append("%s: %d lines; differ from the browser on main: %d" % (label, one["asked"], len(one["on_main"])))
            if sep:
                text.append("%s: %d cases; as the browser has them on main: %d" % (label, one["cases"], one["right_main"]))
            kinds, shown = (("left", one["on_main"]),), main
        else:
            text.append("%s: %d lines; differ from the browser: main %d, with it %d; mended %d, LOST %d"
                        % (label, one["asked"], len(one["on_main"]), len(one["with_it"]), one["mended"],
                           len(one["lost"]) + len(one["turned"])))
            if sep:
                text.append("%s: %d cases; as the browser has them: main %d, with it %d; LOST %d case(s)%s"
                            % (label, one["cases"], one["right_main"], one["right_lot"], len(one["lost_cases"]),
                               "; %d line(s) turned in cases main has wrong" % len(one["turned"]) if one["turned"] else ""))
                if too_wide(one):
                    text.append("%s: main has %d of %d cases right: the cases are cut too wide for anything to be lost by the case. "
                                "Count by the line (no --cases), or cut a case to one thing that is asked: each of the %d turned "
                                "line(s) below is a loss unless its case is one thing main had wrong as a whole"
                                % (label, one["right_main"], one["cases"], len(one["turned"])))
                for case in one["lost_cases"]:
                    text.append("   LOST CASE %s" % case[:140])
            kinds, shown = (("LOST", one["lost"]), ("turned", one["turned"]), ("left", one["left"])), lot
        for kind, questions in kinds:
            for q in questions:
                text.append("   %s %s => %s" % (kind, q[:110], str(shown.get(q, "NO LINE"))[:width]))
                text.append("        the browser%s => %s" % (" " * max(0, min(110, len(q)) - 11), chrome[q][:width]))
                if kind in ("LOST", "turned"):
                    text.append("        main%s => %s" % (" " * max(0, min(110, len(q)) - 4), str(main.get(q))[:width]))
    return "\n".join(text)


def too_wide(one):
    """Lines turned, and main has fewer than one case in ten right: by such cases nothing can be lost."""
    return bool(one.get("turned")) and one["right_main"] * 10 < one["cases"]


def self_test():
    chrome = {"1 a": "x", "1 b": "y", "2 c": "z", "2 d": "w"}
    main = {"1 a": "x", "1 b": "no", "2 c": "no", "2 d": "w"}
    lot = {"1 a": "other", "1 b": "y", "2 c": "no"}
    got = compare(chrome, main, lot, ["1 ", "2 "])
    # Three elements, three properties each: e1 right on main and broken by the pull request; e2 wrong on
    # main in two and wrong with it in another one; e3 wrong on main and mended.
    cb = {"e1: p": "1", "e1: q": "2", "e1: r": "3", "e2: p": "1", "e2: q": "2", "e2: r": "3", "e3: p": "1", "e3: q": "2", "e3: r": "3"}
    cm = dict(cb, **{"e2: p": "no", "e2: q": "no", "e3: p": "no"})
    cl = dict(cb, **{"e1: q": "no", "e2: r": "no"})
    by_case = compare(cb, cm, cl, [], ": ")[0]
    by_line = compare(cb, cm, cl, [])[0]
    text = report("n", cb, cm, cl, [], ": ")
    # Twelve images, each asked its size and a thing main never answers as the browser does; the pull request breaks every size.
    wb = dict([("i%d: size" % i, "40 20") for i in range(12)] + [("i%d: natural" % i, "40 20") for i in range(12)])
    wm = dict(wb, **{"i%d: natural" % i: "0 0" for i in range(12)})
    wide_text = report("n", wb, wm, dict(wm, **{"i%d: size" % i: "40 0" for i in range(12)}), [], ": ")
    still_text = report("n", wb, wm, wm, [], ": ")
    checks = [
        ("a line main has right and the pull request has not is lost", got[0]["lost"] == ["1 a"]),
        ("a line the pull request has right and main has not is mended", got[0]["mended"] == 1),
        ("a line the pull request does not print at all is lost, not skipped", got[1]["lost"] == ["2 d"]),
        ("a line wrong in both is left, and not lost", got[1]["left"] == ["2 c"] and got[1]["mended"] == 0),
        ("with no pull request, what differs on main is listed", compare(chrome, main, None, [])[0]["on_main"] == ["1 b", "2 c"]),
        ("the report says LOST and shows main's answer", "LOST 1" in report("n", chrome, main, lot, ["1 "]) and "main" in report("n", chrome, main, lot, ["1 "])),
        ("by the case: the element main has right and the pull request breaks is the lost case", by_case["lost_cases"] == ["e1"] and by_case["lost"] == ["e1: q"]),
        ("by the case: a line turned in an element main already has wrong is no lost case", by_case["turned"] == ["e2: r"] and "e2" not in by_case["lost_cases"]),
        ("by the case: cases right on main 1, with it 1 (e3 mended, e1 lost)", (by_case["right_main"], by_case["right_lot"]) == (1, 1)),
        ("cases cut too wide (#1006, 10 December: every case has one answer main never has): it says that the lines count",
         "cases are cut too wide" in wide_text and "main has 0 of 12 cases right" in wide_text and "each of the 12 turned" in wide_text),
        ("...and not when main has a case in ten right, or when nothing turned", "cut too wide" not in text and "cut too wide" not in still_text),
        ("by the line, the same page loses two lines", len(by_line["lost"]) == 2 and by_line["turned"] == []),
        ("the report names the lost case and says what turned", "LOST CASE e1" in text and "turned e2: r" in text and "LOST 1 case(s)" in text),
        ("a question without the separator is a case of its own", case_of("no separator here", ": ") == "no separator here"),
    ]
    # NAME.standard: the feature the browser lacks (f) is set apart, the helper beside it (h) is counted.
    sb = {"f one": "threw", "f two": "threw", "h one": "1", "h two": "2", "names": "a b"}
    sm = dict(sb, **{"h two": "no"})
    sl = dict(sb, **{"f one": "[1]", "f two": "[2]", "h one": "broken"})
    found = [re.compile(r"^f ")]
    rest, apart = set_apart(sb, found)
    counted = compare(rest, sm, sl, [])[0]
    said = apart_line("n", apart, sm, sl, found)
    back_rest, back_apart = set_apart(dict(sb, **{"f one": "[1]"}), found)   # the browser has it now; main too; a pull request takes it away
    back = compare(back_rest, dict(sm, **{"f one": "[1]"}), sm, [])[0]
    checks += [
        ("set apart: the lines a pattern finds are counted neither as lost nor as mended", sorted(apart) == ["f one", "f two"] and "f one" not in counted["lost"]),
        ("...the lines beside them are counted as before: one lost", counted["lost"] == ["h one"] and counted["asked"] == 3),
        ("...and it says how many are apart, by which pattern, and how many the pull request changes",
         "2 line(s) set apart" in said and "apart: ^f " in said and "main 0, with it 2; the pull request changes 2" in said),
        ("...in the other direction too: a change back to what the browser lacks is no loss and no mend", back["lost"] == [] and back["mended"] == 0),
        ("no file, no pattern: nothing is set apart", set_apart(sb, patterns("/nonexistent/n.standard")) == (sb, {})),
    ]
    for what, ok in checks:
        print("  [%s] %s" % ("ok  " if ok else "FAIL", what))
    bad = sum(1 for _, ok in checks if not ok)
    print("%d/%d pass" % (len(checks) - bad, len(checks)))
    return 1 if bad else 0


def main_():
    args = sys.argv[1:]
    if not args:
        sys.exit(__doc__)
    if args[0] == "--self-test":
        sys.exit(self_test())
    sep = None
    if args[0] == "--cases":
        if len(args) < 3:
            sys.exit("compare.py --cases SEP NAME [GROUP...]")
        sep, args = args[1], args[2:]
    name, groups = args[0], args[1:]
    chrome, main, lot = load(name + ".chrome"), load(name + ".main"), load(name + ".lot")
    if chrome is None or main is None:
        sys.exit("compare.py: %s.chrome and %s.main are both wanted (tools/watch/try.sh makes them)" % (name, name))
    if not chrome:
        sys.exit("compare.py: %s.chrome has no line `question => answer`: %s" % (name, open(name + ".chrome").read()[:200]))
    found = patterns(name + ".standard")
    chrome, apart = set_apart(chrome, found)
    if not chrome:
        sys.exit("compare.py: %s.standard sets every line of the page apart: nothing is left to count" % name)
    print(report(name, chrome, main, lot, groups, sep))
    if found:
        print(apart_line(name, apart, main, lot, found))
    lost = 0
    if lot is not None:
        for one in compare(chrome, main, lot, groups, sep):
            lost += len(one["lost_cases"])
            if sep and too_wide(one):
                lost += len(one["turned"])      # nothing can be lost by such cases: the lines count
    sys.exit(2 if lost else 0)


if __name__ == "__main__":
    main_()
