# `Intl.Segmenter` segments words

Phase 1551. Phase 1442 gave the engine `Intl.Segmenter` with one granularity,
`grapheme`, and refused the other two with a `RangeError`. This phase adds
`word`: a search box, a word count, a double-click's extent and an editor's
cursor step all want the words of a text, and none of them could ask.

Measured against Node v22.22.3 (ICU 78.2, Unicode 17.0), as every `Intl`
phase here.

## The classes are the oracle's, not a file's

UAX #29's word rules need each code point's `Word_Break` class — seventeen of
them, from `ALetter` to `Regional_Indicator`. The engine's habit, set by the
terminal renderer's grapheme table, is to *derive* such tables by probing
Node's segmenter rather than transcribe a UCD file, and
`tools/gen_word_break_tables.py` does that here: every code point is put in
seventeen contexts, and the pattern of "did this come back as one segment?"
is its fingerprint. Two of the probes do work the obvious ones cannot —
WB9/WB10 join a letter to a number in both directions, so `a` and `1`
fingerprint alike until `c + ",1"` (a MidNum, which joins numerics and not
letters) and `c + ":a"` (a MidLetter, the other way) separate them. A
regional indicator has no neighbour of its own class to test with (`RI + c`
is one segment exactly when `c` is an indicator), and without that probe
every `!` in the table became an indicator.

The result is `include/litebird/render/WordBreakTables.hpp`: 2,321 class
ranges and 2,850 Extended_Pictographic ranges (WB3c's set, which the same
probes find: `ZWJ + c` is one segment when `c` is emoji). The rules are in
`src/render/WordBounds.cpp` — WB1 to WB16, with WB4's "ignore Extend, Format
and ZWJ" done by looking back past them, and WB15/WB16's pairing by counting
the run of indicators before each one.

## `isWordLike` is a different question

ECMA-402 puts `isWordLike` on the segment data object for `word` granularity
and nowhere else. Node's answer is ICU's and not the word classes': a segment
is word-like when it holds a character that is **Alphabetic or a decimal
digit**. So `_` alone is not (`ExtendNumLet` is not a letter), `3.14` is,
`²` and `½` are not (Neither in General_Category), and a Han character is —
which is why the implementation asks the engine's Unicode property tables
rather than its word classes.

## Measured

`tests/suites/1551-intl-segmenter-segments-words.cpp`: **45 strings** and the
segments they make, and **15 rows** of the object's shape.

- words and their punctuation: `Hello, world!` is five segments; `can't`,
  `3.14`, `1,000`, `A.B.C` and `e.g.` stay whole; `--` is two.
- the extenders: `under_score` and `x_y_z` are one segment each, `_` alone is
  one segment and not word-like.
- emoji and flags: `😀👍🏽` is two segments (the ZWJ sequence one cluster and
  one segment), `🇬🇭🇺🇸` is two pairs, neither word-like.
- newlines: `x\r\ny` is `x`, `\r\n`, `y` — CR × LF is WB3 and the pair is one
  segment.
- scripts whose words are letters: Greek, Cyrillic, Devanagari and Thai agree
  with ICU.
- the shape: `resolvedOptions().granularity` is what the object was made with,
  `isWordLike` is absent from grapheme segments, `containing()` answers the
  segment an index falls in (and `undefined` outside the text), and a bad
  granularity still throws Node's sentence.

## Two divergences, named

1. **Han, Hiragana and Hangul are dictionary words in ICU.** `日本語` is one
   segment there and `日`, `本`, `語` here, and `한국어` likewise: UAX #29
   leaves those scripts `Other`, so what this engine answers is the possible-word
   boundary, and the dictionary that joins them is data it does not carry.
   Katakana is a class of its own and agrees (`カタカナ・テスト`).
2. **`sentence` is still a `RangeError`**, and the suite's row says so in
   Node's own words. That granularity is the rest of the row
   ([the task](../tasks/1311-the-rest-of-intl.md)) and is not claimed here.
