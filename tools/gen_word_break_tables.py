#!/usr/bin/env python3
"""Generate the engine's UAX #29 word-boundary class table.

`Intl.Segmenter` with `granularity: "word"` needs UAX #29's Word_Break
classes: which code points are letters and which are numerics, which are the
six "between two of the same" classes (`:`, `,`, `.`, `'`, `"`), which extend a
word without being one (`Extend`, `Format`, `ZWJ`), and which pair with
themselves (the regional indicators).

Like the terminal renderer's grapheme table (`tools/gen_terminal_grapheme_tables.py`),
every class below is *derived by probing* Node.js v22.22.3's segmenter -- ICU
78.2, Unicode 17.0, the same oracle the rest of the engine's Unicode tables are
held against -- rather than read from a UCD file. A code point is probed by
putting it in sixteen contexts and asking whether the whole string came back as
one segment; the pattern of answers is the code point's fingerprint, and every
code point with the same fingerprint has the same class. The sixteen
representatives below name the fingerprints, so the classification is the
oracle's and not a list somebody typed:

  ALetter `a`, Hebrew_Letter `א`, Numeric `1`, Katakana `カ`, ExtendNumLet `_`,
  MidLetter `:`, MidNum `,`, MidNumLet `.`, Single_Quote `'`, Double_Quote `"`,
  WSegSpace ` `, Extend/Format/ZWJ U+0301, Regional_Indicator U+1F1E6, and
  Other U+3002 (a full stop that joins nothing).

A regional indicator is the one class with no letter to stand beside it: two
of them pair (WB15/WB16), so `RI + c` is one segment exactly when `c` is one
too, which is how the table finds them -- without that probe an Other code
point fingerprints like an indicator and every `!` becomes one.

Two probes do the work a letter and a number cannot do between them: WB9/WB10
join a letter to a number in both directions, so `a` and `1` fingerprint the
same. `c + ",1"` tells them apart -- WB11/WB12 join a numeric across a
MidNum, and nothing joins a letter across one -- and `c + ":a"` does the same
with MidLetter on the other side.

The same run records the Extended_Pictographic set, which WB3c needs: a
`ZWJ + c` that is one segment is an emoji ZWJ sequence, so `c` is
Extended_Pictographic.

The generated header holds sorted ranges; `class_of` binary-searches them. Run
this script only when the oracle changes: it takes about two minutes over every
code point.
"""

import json
import subprocess
import sys

NODE_SCRIPT = r'''
const seg = new Intl.Segmenter('en', {granularity: 'word'});
const joined = (s) => { let n = 0; for (const _ of seg.segment(s)) n++; return n === 1; };
const RI = String.fromCodePoint(0x1F1E6);
const probes = [
  (c) => 'a' + c, (c) => '1' + c, (c) => c + 'a', (c) => c + '1',
  (c) => '\u30AB' + c, (c) => c + '\u30AB', (c) => '\u05D0' + c,
  (c) => 'a' + c + 'a', (c) => '1' + c + '1', (c) => '\u05D0' + c + '\u05D0',
  (c) => '\u30AB' + c + '\u30AB', (c) => ' ' + c + ' ',
  (c) => '\u200D' + c, (c) => c + ',1', (c) => c + ':a', (c) => c + '"\u05D0',
  (c) => RI + c,
];
const names = {
  other: '\u3002', aletter: 'a', hebrew: '\u05D0', numeric: '1',
  katakana: '\u30AB', extendnumlet: '_', midletter: ':', midnum: ',',
  midnumlet: '.', singlequote: "'", doublequote: '"', wsegspace: ' ',
  ignore: '\u0301', regional: '\u{1F1E6}', extpict: '\u{1F600}',
};
const maskOf = (c) => probes.map((p) => joined(p(c)) ? '1' : '0').join('');
const byMask = new Map();
for (const [name, c] of Object.entries(names)) byMask.set(maskOf(c), name);
const out = {classes: [], extpict: [], unmatched: 0, byMask: {} , representative: {}};
for (const [mask, name] of byMask) { out.byMask[mask] = name; out.representative[name] = mask; }
let start = 0, last = null;
const push = (lo, hi, cls) => { if (hi >= lo) out.classes.push([lo, hi, cls]); };
for (let cp = 0; cp <= 0x10FFFF; cp++) {
  if (cp >= 0xD800 && cp <= 0xDFFF) { if (last !== null) { push(start, cp - 1, last); last = null; } continue; }
  const c = String.fromCodePoint(cp);
  const mask = maskOf(c);
  let cls = byMask.get(mask);
  if (cls === undefined) { cls = 'other'; out.unmatched++; }
  // The ZWJ probe is the Extended_Pictographic bit, and only the class that
  // is not an "ignore" one can be: an Extend joins a ZWJ by WB4 as well.
  if (cls === 'other' && mask[12] === '1') { cls = 'extpict'; }
  if (cls === 'extpict') out.extpict.push([cp, cp]);
  if (cp === 0x0D) cls = 'cr'; else if (cp === 0x0A) cls = 'lf';
  else if (cp === 0x0B || cp === 0x0C || cp === 0x85 || cp === 0x2028 || cp === 0x2029) cls = 'newline';
  else if (cp === 0x200D) cls = 'zwj';
  if (cls === last && cp !== 0xD800) { continue; }
  if (last !== null) push(start, cp - 1, last);
  start = cp; last = cls;
}
if (last !== null) push(0x10FFFF, 0x10FFFF, last);
console.log(JSON.stringify(out));
'''


def main() -> int:
    result = subprocess.run(["node", "-e", NODE_SCRIPT], capture_output=True, text=True, check=True)
    data = json.loads(result.stdout)
    if data["unmatched"]:
        print(f"note: {data['unmatched']} code points matched no representative; they are Other",
              file=sys.stderr)
    names_cpp = {
        "other": "Other", "extpict": "Other", "cr": "CR", "lf": "LF", "newline": "Newline", "ignore": "Ignore",
        "zwj": "ZWJ", "wsegspace": "WSegSpace", "aletter": "ALetter", "hebrew": "HebrewLetter",
        "numeric": "Numeric", "katakana": "Katakana", "extendnumlet": "ExtendNumLet",
        "midletter": "MidLetter", "midnum": "MidNum", "midnumlet": "MidNumLet",
        "singlequote": "SingleQuote", "doublequote": "DoubleQuote", "regional": "RegionalIndicator",
    }
    body = "\n".join(
        "    {0x%04X, 0x%04X, WordClass::%s}," % (lo, hi, names_cpp[cls])
        for lo, hi, cls in data["classes"]
    )
    ext = "\n".join("    {0x%04X, 0x%04X}," % (lo, hi) for lo, hi in data["extpict"])
    head = (
        "#pragma once\n\n"
        "// Auto-generated by tools/gen_word_break_tables.py -- DO NOT EDIT BY HAND.\n"
        "// UAX #29 Word_Break classes for Unicode 17.0, derived by probing Node.js\n"
        "// v22.22.3's `Intl.Segmenter` (ICU 78.2) rather than read from a UCD file, and\n"
        "// the Extended_Pictographic set WB3c needs. "
        + str(len(data["classes"])) + " ranges, " + str(len(data["extpict"]))
        + " Extended_Pictographic ranges.\n\n"
        "#include <cstddef>\n"
        "#include <cstdint>\n\n"
        "namespace litebird {\n\n"
        "enum class WordClass : std::uint8_t {\n"
        "    Other,\n    CR,\n    LF,\n    Newline,\n"
        "    Ignore,   // Extend, Format and ZWJ: WB4 ignores them\n"
        "    ZWJ,      // U+200D alone, for WB3c\n"
        "    WSegSpace,\n    ALetter,\n    HebrewLetter,\n    Numeric,\n    Katakana,\n"
        "    ExtendNumLet,\n    MidLetter,\n    MidNum,\n    MidNumLet,\n"
        "    SingleQuote,\n    DoubleQuote,\n    RegionalIndicator,\n};\n\n"
        "namespace word_break {\n\n"
        "struct ClassRange {\n    std::uint32_t lo;\n    std::uint32_t hi;\n    WordClass cls;\n};\n\n"
        "struct CodePointRange {\n    std::uint32_t lo;\n    std::uint32_t hi;\n};\n\n"
        "inline constexpr ClassRange kClasses[] = {\n" + body + "\n};\n\n"
        "inline constexpr CodePointRange kExtendedPictographic[] = {\n" + ext + "\n};\n\n"
        "inline constexpr std::size_t kClassCount = sizeof(kClasses) / sizeof(kClasses[0]);\n"
        "inline constexpr std::size_t kExtendedPictographicCount =\n"
        "    sizeof(kExtendedPictographic) / sizeof(kExtendedPictographic[0]);\n\n"
        "} // namespace word_break\n} // namespace litebird\n"
    )
    path = "include/litebird/render/WordBreakTables.hpp"
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(head)
    print("%s: %d class ranges, %d ExtPict ranges" % (path, len(data["classes"]), len(data["extpict"])))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
