# Finding 697 — the Big5 single-byte row was stale

**Severity:** none in the engine. The row said a table row asking for Big5
0x80 to be U+0080 "describes correct behaviour and should be struck". The
engine already answers the standard's behaviour, and that row was no longer
in the table to strike. What was left was this row's own open clause.

**Evidence on `main`:**

| input | WHATWG (the engine) | Node v22.22.3 (ICU) |
|---|---|---|
| Big5 `0x80` | U+FFFD | U+0080 |
| Big5 `0xFF` | U+FFFD | U+F8F8 |
| Big5 `0x81` alone | U+FFFD | U+FFFD |
| Big5 `0xA4` alone (a lead byte with nothing after it) | U+FFFD | U+FFFD |
| Big5 `0xA4 0x40` | U+4E00 (一, the first pair of the index) | U+4E00 |

The engine was measured with `--dump-dom` on a page that runs
`new TextDecoder('big5')`. `tests/suites/245-big5-single-bytes.cpp` pins
`0x80` and `0xFF` to U+FFFD and the eight corpus cases from
`tests/wpt/encoding/legacy-mb-tchinese/big5/big5_errors.html`.

(The last two rows were one until the landing session corrected it, in #699
on 3 December 2026: it said that `0xA4 0x40` gave U+FFFD in both, "the pair
is absent". What had been measured was `0xA4` alone, as the phase file
records. The pair decodes in both, measured on `main` with this finding in
it: `a4 -> U+FFFD`, `a4 40 -> U+4E00`, `a4 41 -> U+4E59`, in the engine and
in Node v22.22.3 alike.)

**The disagreement with Node is known.** Finding 288 records ICU as wrong
about three tables, and Big5 0x80 is one of the behaviours the suite's header
explains. A test262-style oracle run against Node would flag it. It must not
be "fixed" to match Node.

**What this does not change:** no engine code. The row's open clause is
closed by the evidence above.
