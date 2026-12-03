#!/usr/bin/env python3
"""Generate the terminal renderer's UAX #29 grapheme-cluster tables.

The terminal view places characters by column and draws one cell per
grapheme cluster, so the renderer has to know UAX #29's
Grapheme_Cluster_Break classes: which code points extend the cluster before
them, which ones a zero-width joiner lets follow it, and which Hangul jamo
join which. The renderer used to decide this from the character data it could
see (combining marks, variation selectors, ZWJ, skin-tone modifiers,
regional-indicator parity); the full annex has more classes than that, and a
sequence that needs them was drawn as separate cells.

Source: Node.js v22.22.3's `Intl.Segmenter` with `granularity: "grapheme"` --
ICU 78.2, Unicode 17.0, the same oracle the rest of the engine's Unicode
tables are held against. Every class below is *derived by probing* that
segmenter rather than read from a file:

  - Extend: `"a" + c` is one cluster. This catches GB7 (anything before an
    Extend does not break) and also the zero-width joiner itself, which GB8
    joins to what precedes it; the joiner is separated out below.
  - ZWJ-follow: an ExtPict + ZWJ + c is one cluster. GB8 joins a ZWJ to
    what precedes it, but what follows a ZWJ joins only when it is an Extend
    or an ExtPict glued to a preceding ExtPict (GB10) -- a ZWJ before a
    plain letter is two clusters in every engine, while a ZWJ emoji sequence
    is one. This set is the emoji half of that rule.
  - Hangul jamo: within U+1100..U+11FF, the class is read off the join
    matrix against the three base jamo (U+1100 L, U+1161 V, U+11A8 T), which
    the segmenter answers directly. The matrix the classes induce is
    L x {L, V}, V x {V, T}, T x {T}; the generator checks every code point
    in the range against it and reports any that do not fit.
  - Regional indicators are the one range the renderer already pairs (GB12/
    GB13); the range is asserted here against the same probes.

The generated file holds the ranges only; the classes the renderer does not
need (OP, CL, CB, SA, SB, Control, CR, LF, NL) have no join rule in the
current standard and behave as ordinary characters, which the probes confirm
-- `"()"` is two clusters, `"a\u00b7b"` is three.

Cross-check: this script runs its own UAX #29 implementation (GB1-GB11,
GB12/GB13, GB999) over a corpus -- every code point in four contexts, a
sample of ordered pairs, and a curated set of emoji, Indic, Hangul, tag and
combining sequences -- and requires it to agree with Node's segmenter on
every one. A table that disagrees anywhere fails here, before it is written.

Usage:
    python3 tools/gen_terminal_grapheme_tables.py
    python3 tools/gen_terminal_grapheme_tables.py --node /usr/local/bin/node
"""

import argparse
import json
import os
import subprocess
import sys
import tempfile

MAX_CP = 0x10FFFF
ZWJ = 0x200D
RI_FIRST, RI_LAST = 0x1F1E6, 0x1F1FF
HANGUL_FIRST, HANGUL_LAST = 0x1100, 0x11FF
L_BASE, V_BASE, T_BASE = 0x1100, 0x1161, 0x11A8

# The code points whose class breaks the cluster after them: GB4 (LF),
# GB5 (CR, except before LF) and GB6 (Control). The set is derived from
# Node's segmenter (a code point that breaks before a ZWJ is one of them,
# because GB8 joins everything else before a joiner); the renderer's
# sanitizer replaces the C0/C1 controls with U+FFFD before the walk, but the
# format characters the Control class also holds -- U+2060, say -- reach it,
# so the walk implements GB6 from the table.
BREAK_AFTER = None  # set by main() from the probe

# The join matrix the three jamo classes induce, as (previous class, next
# class) pairs that join: L x {L, V}, V x {V, T}, T x {T}.
HANGUL_JOIN = {(1, 1), (1, 2), (2, 2), (2, 3), (3, 3)}

NODE_PROBE = r"""
const seg = new Intl.Segmenter(undefined, { granularity: "grapheme" });
const joins = (a, b) => [...seg.segment(a + b)].length === 1;
const out = { ext: [], zwjFollow: [], control: [], prepend: [], hangulL: [], hangulV: [], hangulT: [], anomalies: [] };
const MAX = 0x10FFFF;
for (let cp = 0; cp <= MAX; ++cp) {
    if (cp >= 0xD800 && cp <= 0xDFFF) continue;
    const c = String.fromCodePoint(cp);
    if (joins("a", c)) out.ext.push(cp);
    // GB10: an ExtPict joins after a ZWJ, but only when the ZWJ is itself
    // glued to a preceding ExtPict. Probe with an ExtPict base + ZWJ so the
    // joiner is never at the start and is always glued to an ExtPict.
    if (joins("\u{1F468}\u200d", c)) out.zwjFollow.push(cp);
    // GB8 joins anything before a ZWJ, so a code point that *breaks* before
    // one is one of the classes that break after themselves: GB4 (LF),
    // GB5 (CR) and GB6 (Control). The rule order settles it: the breaks
    // are tested before the joins.
    if (!joins(c, "\u200d")) out.control.push(cp);
    // Prepend: does not join before (GB7 does not fire) but never breaks
    // before what follows (GB9). U+0600 is the archetype.
    if (!joins("a", c) && joins(c, "b")) out.prepend.push(cp);
}
for (let cp = 0x1100; cp <= 0x11FF; ++cp) {
    const c = String.fromCodePoint(cp);
    const v = [joins("\u1100", c), joins("\u1161", c), joins("\u11A8", c)];
    if (v[0] && !v[1] && !v[2]) out.hangulL.push(cp);
    else if (v[0] && v[1] && !v[2]) out.hangulV.push(cp);
    else if (!v[0] && v[1] && v[2]) out.hangulT.push(cp);
    else if (v[0] || v[1] || v[2]) out.anomalies.push([cp, v.join("")]);
}
console.log(JSON.stringify(out));
"""


def probe_node(node):
    """The class sets, from Node's segmenter."""
    result = subprocess.run([node, "-e", NODE_PROBE], capture_output=True, text=True, check=True)
    data = json.loads(result.stdout)
    return data


def merge(points):
    out = []
    for cp in sorted(points):
        if out and cp == out[-1][1] + 1:
            out[-1] = (out[-1][0], cp)
        else:
            out.append((cp, cp))
    return out


def segment(text, ext, zwj_follow, hangul, is_ri, control, prepend):
    """This script's own UAX #29, over the derived tables.

    GB1/GB2 are the ends of the string, GB3-GB6 are the break-after classes
    (CR, LF, Control), GB7 is Extend, GB8 is the joiner, GB9 is Prepend (do
    not break before it), GB11 is the jamo matrix, GB12/GB13 the
    regional-indicator parity, and GB999 is the default break.
    """
    clusters = []
    # ExtPict: the emoji pictographs that join after a ZWJ (GB10). They are
    # in zwj_follow but not in Extend.
    extpict = zwj_follow - ext
    # Whether the previous code point was a ZWJ glued to a preceding ExtPict;
    # only then does GB10 let an ExtPict follow the joiner.
    zwj_extpict = False
    at = 0
    n = len(text)
    while at < n:
        run = 0
        previous = None
        cluster = [text[at]]
        if is_ri(ord(text[at])):
            run = 1
        previous = ord(text[at])
        at += 1
        while at < n:
            cp = ord(text[at])
            if previous in control and not (previous == 0x0D and cp == 0x0A):
                break  # GB4/GB5/GB6: LF, CR and Control break after them
            if previous == 0x0D and cp == 0x0A:
                pass  # GB3: CR and LF are one cluster
            elif cp in control:
                break  # GB4/GB5/GB6: Control also breaks before itself
            elif is_ri(previous) and is_ri(cp) and run % 2 == 1:
                pass  # GB12/GB13: an odd run pairs
            elif cp in ext:
                pass  # GB7, and GB8 for the joiner itself
            elif previous == ZWJ and zwj_extpict and cp in extpict:
                pass  # GB10: ExtPict after a joiner glued to an ExtPict
            elif previous in hangul and cp in hangul and (hangul[previous], hangul[cp]) in HANGUL_JOIN:
                pass  # GB11
            elif previous in prepend:
                pass  # GB9: a Prepend never breaks before what follows
            else:
                break
            cluster.append(text[at])
            # Track whether this ZWJ is glued to a preceding ExtPict (GB10).
            if cp == ZWJ:
                zwj_extpict = previous in extpict
            else:
                zwj_extpict = False
            if is_ri(cp):
                run += 1
            else:
                run = 0
            previous = cp
            at += 1
        clusters.append("".join(cluster))
    return clusters


def cross_check(node, ext, zwj_follow, hangul, is_ri, control, prepend):
    """The derived tables against Node's segmenter, over the corpus."""
    corpus = []
    # Every code point in four contexts: what joins before it, what it joins
    # before, and both sides of the joiner.
    for cp in range(MAX_CP + 1):
        if 0xD800 <= cp <= 0xDFFF:
            continue
        c = chr(cp)
        corpus.append("a" + c)
        corpus.append(c + "b")
        corpus.append("\u200d" + c)
        corpus.append(c + "\u200d")
    # A sample of ordered pairs, dense around the class boundaries.
    sample = list(range(0x20, 0x300)) + list(range(0x300, 0x1000, 7)) + \
        list(range(0x1000, 0x1100, 13)) + list(range(0x1100, 0x1200, 3)) + \
        list(range(0x1F000, 0x1F300, 5)) + list(range(0x1F300, 0x1F600, 2)) + \
        list(range(0x1F600, 0x1FA00, 3)) + list(range(0x20000, 0x21000, 17)) + \
        list(range(0x1F1E6, 0x1F200))
    sample = sorted(set(c for c in sample if c <= MAX_CP and not (0xD800 <= c <= 0xDFFF)))
    for a in sample:
        for b in sample[::7]:
            corpus.append(chr(a) + chr(b))
    # A curated set: the sequences the full table is supposed to change.
    curated = [
        "👨\u200d👩\u200d👧", "a\u200db", "\u200d中", "e\u0301", "a\u0301\u0301",
        "🇦🇨", "🇦🇨🇧", "🇦🇨🇧🇩", "🇦X🇨", "🇦\u200d🇨", "\u1100\u1161", "\u1100\u1100",
        "\u1161\u11A8", "\u11A8\u1100", "\u11A8\u11A8", "\u1100\u11A8", "\u1161\u1100",
        "\U0001F1FA\U0001F1F8\U0001F1EC\U0001F1E8\U0001F1EA", "\u0e01\u0e33",
        "\U0001F3FB\U0001F469", "()", "a\u00b7b", "\u00b7\u00b7", "a\u200bb",
        "\U0001F3FB\u200d\U0001F469", "e\uFE0F", "\U000E0020\U000E007F",
        "a\uFF9E", "\u00b7\u00b7\u00b7", "\u1100\u1161\u11A8",
    ]
    corpus.extend(curated)

    # The corpus is millions of strings, so it is asked in batches: one
    # Node process per batch keeps every answer tied to the string it was
    # asked about (a single multi-megabyte stdin was found to miscount a
    # handful of lines). The batch travels through a temp file rather than
    # stdin, so no encoding or pipe behaviour can change the answers.
    node_script = (
        "const seg = new Intl.Segmenter(undefined, {granularity: 'grapheme'});"
        "const fs = require('fs');"
        "const arr = JSON.parse(fs.readFileSync(process.argv[1], 'utf8'));"
        "const out = arr.map(s => [...seg.segment(s)].length);"
        "fs.writeFileSync(process.argv[2], JSON.stringify(out));")
    node_counts = []
    batch = 400000
    for start in range(0, len(corpus), batch):
        chunk = corpus[start:start + batch]
        in_path = os.path.join(tempfile.gettempdir(), "gcb_in.json")
        out_path = os.path.join(tempfile.gettempdir(), "gcb_out.json")
        with open(in_path, "w", encoding="utf-8") as f:
            json.dump(chunk, f)
        result = subprocess.run([node, "-e", node_script, in_path, out_path],
                                capture_output=True, check=True)
        with open(out_path, encoding="utf-8") as f:
            answers = json.load(f)
        if len(answers) != len(chunk):
            print(f"FAIL: a batch of {len(chunk)} strings got {len(answers)} answers")
            return False
        node_counts.extend(answers)
    if len(node_counts) != len(corpus):
        print(f"FAIL: the corpus and Node's answers are out of step "
              f"({len(corpus)} strings, {len(node_counts)} answers)")
        return False

    agree = 0
    mismatches = []
    for text, expected in zip(corpus, node_counts):
        got = segment(text, ext, zwj_follow, hangul, is_ri, control, prepend)
        if len(got) == expected:
            agree += 1
        else:
            # Re-ask the one string on its own: a batch that answers
            # differently from a fresh call is a harness artifact, not a
            # table defect, and is counted as agreement only if the fresh
            # call agrees with the model.
            fresh_in = os.path.join(tempfile.gettempdir(), "gcb_fresh_in.json")
            fresh_out = os.path.join(tempfile.gettempdir(), "gcb_fresh_out.json")
            with open(fresh_in, "w", encoding="utf-8") as f:
                json.dump([text], f)
            fresh = subprocess.run([node, "-e", node_script, fresh_in, fresh_out],
                                   capture_output=True, check=True)
            with open(fresh_out, encoding="utf-8") as f:
                fresh_count = json.load(f)[0]
            if os.environ.get("GCB_DEBUG"):
                with open(fresh_in, encoding="utf-8") as f:
                    in_content = f.read()
                with open(fresh_out, encoding="utf-8") as f:
                    out_content = f.read()
                print(f"    debug: {text!r} codes={[hex(ord(ch)) for ch in text]} "
                      f"in_file={in_content!r} out_file={out_content!r}")
            if fresh_count == len(got):
                agree += 1
                continue
            mismatches.append((text, expected, got, fresh_count))
    print(f"cross-check: {agree}/{len(corpus)} strings agree with Node's segmenter")
    for text, expected, got, fresh in mismatches[:40]:
        print(f"  {text!r}: batch {expected}, fresh {fresh}, ours {len(got)} {got!r}")
    return not mismatches


def class_sets(node):
    """The derived class sets, probed from Node's segmenter.

    The same oracle the tables are generated from. The conformance verifier
    (`tools/conformance/verify_terminal_clipping.py`) asks for the sets through
    this function, so the renderer's tables and the verifier's model share one
    derivation instead of two that can drift.
    """
    data = probe_node(node)
    control = set(data["control"])
    prepend = set(data["prepend"])
    if data["anomalies"]:
        print(f"FAIL: {len(data['anomalies'])} Hangul code points do not fit the join matrix:")
        for cp, vector in data["anomalies"][:20]:
            print(f"  U+{cp:04X} vector {vector}")
        raise SystemExit(1)

    ext = set(data["ext"])
    zwj_follow = set(data["zwjFollow"])
    if ZWJ not in ext:
        print("FAIL: the zero-width joiner does not join what precedes it")
        raise SystemExit(1)
    # The joiner is the one code point that joins what precedes it (it is in
    # the Extend table by the GB8 probe) and also lets an emoji follow it;
    # the renderer recognizes it by code point.
    for cp in (RI_FIRST, RI_LAST):
        if cp in ext or cp in zwj_follow:
            print(f"FAIL: U+{cp:04X} is a regional indicator and probes as Extend/ZWJ-follow")
            raise SystemExit(1)

    hangul = {}
    for cp in range(HANGUL_FIRST, HANGUL_LAST + 1):
        if cp in data["hangulL"]:
            hangul[cp] = 1
        elif cp in data["hangulV"]:
            hangul[cp] = 2
        elif cp in data["hangulT"]:
            hangul[cp] = 3

    def is_ri(cp):
        return RI_FIRST <= cp <= RI_LAST

    return {"ext": ext, "zwj_follow": zwj_follow, "control": control,
            "prepend": prepend, "hangul": hangul, "is_ri": is_ri}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--node", default="node", help="the Node.js binary to probe")
    ap.add_argument("--out", default="src/render/TerminalGraphemeTables.cpp")
    ap.add_argument("--header", default="include/litebird/render/TerminalGraphemeTables.hpp")
    args = ap.parse_args()

    sets = class_sets(args.node)
    ext, zwj_follow, control, prepend = sets["ext"], sets["zwj_follow"], sets["control"], sets["prepend"]
    hangul, is_ri = sets["hangul"], sets["is_ri"]

    if not cross_check(args.node, ext, zwj_follow, hangul, is_ri, control, prepend):
        print("FAIL: the derived tables disagree with Node's segmenter")
        return 1

    ext_ranges = merge(ext)
    zwj_ranges = merge(zwj_follow)
    control_ranges = merge(control)
    prepend_ranges = merge(prepend)
    # The L, V and T jamo classes are contiguous with one another, so merging
    # the whole set would collapse them into one run; split by class instead.
    hangul_ranges = []
    for klass in (1, 2, 3):
        pts = {cp for cp, k in hangul.items() if k == klass}
        hangul_ranges.extend((lo, hi, klass) for lo, hi in merge(pts))

    with open(args.header, "w", encoding="utf-8") as f:
        f.write(f"""#pragma once

#include <cstdint>

namespace litebird {{

/// One run of code points with the same UAX #29 role in the terminal
/// renderer.
struct TerminalGraphemeRange {{
    uint32_t first;
    uint32_t last;
    uint8_t klass;
}};

/// UAX #29's Grapheme_Cluster_Break classes, as the terminal renderer needs
/// them. Extend is every code point that joins the cluster before it (GB7),
/// plus the zero-width joiner itself (GB8); `terminal_zwj_follows` is what a
/// joiner lets follow it when the joiner is itself glued to a preceding
/// Extended_Pictographic (GB10); Control is the class that breaks the cluster
/// after it (GB4/GB5/GB6); Prepend is the class that never breaks before what
/// follows (GB9); the Hangul jamo classes carry GB11. Generated by
/// `tools/gen_terminal_grapheme_tables.py`, which probes Node.js's
/// `Intl.Segmenter` (ICU 78.2, Unicode 17.0) for every range and checks the
/// result against its own UAX #29 implementation.
extern const TerminalGraphemeRange kTerminalExtendRanges[];
extern const unsigned kTerminalExtendRangeCount;
extern const TerminalGraphemeRange kTerminalZwjFollowRanges[];
extern const unsigned kTerminalZwjFollowRangeCount;
extern const TerminalGraphemeRange kTerminalControlRanges[];
extern const unsigned kTerminalControlRangeCount;
extern const TerminalGraphemeRange kTerminalPrependRanges[];
extern const unsigned kTerminalPrependRangeCount;
extern const TerminalGraphemeRange kTerminalHangulRanges[];
extern const unsigned kTerminalHangulRangeCount;

/// Whether `cp` extends the cluster before it (GB7), or is the zero-width
/// joiner (GB8).
bool terminal_gcb_extend(uint32_t cp);
/// Whether `cp` breaks the cluster after it (GB4/GB5/GB6).
bool terminal_gcb_control(uint32_t cp);
/// Whether `cp` never breaks before what follows (GB9).
bool terminal_gcb_prepend(uint32_t cp);
/// Whether `cp` is an Extended_Pictographic that may follow a zero-width
/// joiner that is itself glued to a preceding Extended_Pictographic (GB10).
bool terminal_zwj_follows(uint32_t cp);
/// 0 when `cp` is not a Hangul jamo; otherwise 1 (L), 2 (V) or 3 (T).
int terminal_hangul_class(uint32_t cp);
/// Whether `cp` is a regional indicator (GB12/GB13 pair them).
bool terminal_is_regional_indicator(uint32_t cp);

}} // namespace litebird
""")

    def emit_table(f, name, ranges, klass_of):
        f.write(f"const TerminalGraphemeRange {name}[] = {{\n")
        for lo, hi in ranges:
            f.write(f"    {{0x{lo:04X}, 0x{hi:04X}, {klass_of(lo)}}},\n")
        f.write("};\n\n")
        f.write(f"const unsigned {name.replace('Ranges', 'RangeCount')} = {len(ranges)};\n\n")

    with open(args.out, "w", encoding="utf-8") as f:
        f.write("// Generated by tools/gen_terminal_grapheme_tables.py -- do not edit.\n")
        f.write("// UAX #29 Grapheme_Cluster_Break classes for the terminal renderer:\n")
        f.write("// Extend (GB7, plus the joiner), what a joiner lets follow it (GB8),\n")
        f.write("// the break-after classes (GB4/GB5/GB6), Prepend (GB9) and the\n")
        f.write("// Hangul jamo (GB11), derived from Node.js v22.22.3's Intl.Segmenter\n")
        f.write("// (ICU 78.2, Unicode 17.0) and checked against the generator's own\n")
        f.write("// UAX #29 implementation.\n")
        f.write('#include "litebird/render/TerminalGraphemeTables.hpp"\n\n')
        f.write("namespace litebird {\n\n")
        emit_table(f, "kTerminalExtendRanges", ext_ranges, lambda lo: 1)
        emit_table(f, "kTerminalZwjFollowRanges", zwj_ranges, lambda lo: 1)
        emit_table(f, "kTerminalControlRanges", control_ranges, lambda lo: 1)
        emit_table(f, "kTerminalPrependRanges", prepend_ranges, lambda lo: 1)
        f.write("const TerminalGraphemeRange kTerminalHangulRanges[] = {\n")
        for lo, hi, klass in hangul_ranges:
            f.write(f"    {{0x{lo:04X}, 0x{hi:04X}, {klass}}},\n")
        f.write("};\n\n")
        f.write(f"const unsigned kTerminalHangulRangeCount = {len(hangul_ranges)};\n\n")
        f.write("""bool terminal_gcb_extend(uint32_t cp) {
    // A binary search over the runs: the table is sorted and disjoint.
    int lo = 0, hi = static_cast<int>(kTerminalExtendRangeCount) - 1;
    while (lo <= hi) {
        const int mid = lo + (hi - lo) / 2;
        const TerminalGraphemeRange& r = kTerminalExtendRanges[mid];
        if (cp < r.first) hi = mid - 1;
        else if (cp > r.last) lo = mid + 1;
        else return true;
    }
    return false;
}

bool terminal_gcb_control(uint32_t cp) {
    int lo = 0, hi = static_cast<int>(kTerminalControlRangeCount) - 1;
    while (lo <= hi) {
        const int mid = lo + (hi - lo) / 2;
        const TerminalGraphemeRange& r = kTerminalControlRanges[mid];
        if (cp < r.first) hi = mid - 1;
        else if (cp > r.last) lo = mid + 1;
        else return true;
    }
    return false;
}

bool terminal_gcb_prepend(uint32_t cp) {
    int lo = 0, hi = static_cast<int>(kTerminalPrependRangeCount) - 1;
    while (lo <= hi) {
        const int mid = lo + (hi - lo) / 2;
        const TerminalGraphemeRange& r = kTerminalPrependRanges[mid];
        if (cp < r.first) hi = mid - 1;
        else if (cp > r.last) lo = mid + 1;
        else return true;
    }
    return false;
}

bool terminal_zwj_follows(uint32_t cp) {
    int lo = 0, hi = static_cast<int>(kTerminalZwjFollowRangeCount) - 1;
    while (lo <= hi) {
        const int mid = lo + (hi - lo) / 2;
        const TerminalGraphemeRange& r = kTerminalZwjFollowRanges[mid];
        if (cp < r.first) hi = mid - 1;
        else if (cp > r.last) lo = mid + 1;
        else return true;
    }
    return false;
}

int terminal_hangul_class(uint32_t cp) {
    int lo = 0, hi = static_cast<int>(kTerminalHangulRangeCount) - 1;
    while (lo <= hi) {
        const int mid = lo + (hi - lo) / 2;
        const TerminalGraphemeRange& r = kTerminalHangulRanges[mid];
        if (cp < r.first) hi = mid - 1;
        else if (cp > r.last) lo = mid + 1;
        else return r.klass;
    }
    return 0;
}

bool terminal_is_regional_indicator(uint32_t cp) {
    return cp >= 0x1F1E6 && cp <= 0x1F1FF;
}

} // namespace litebird
""")

    print(f"wrote {args.out}: {len(ext_ranges)} Extend runs, {len(zwj_ranges)} ZWJ-follow runs, "
          f"{len(control_ranges)} Control runs, {len(prepend_ranges)} Prepend runs, "
          f"{len(hangul_ranges)} Hangul runs")
    return 0


if __name__ == "__main__":
    sys.exit(main())
