# Intl.Segmenter segments sentences

**Phase 1578** adds the third granularity to `Intl.Segmenter`: `grapheme`
(Phase 1442) and `word` (Phase 1551) were there and `granularity: "sentence"`
was refused with a `RangeError` that said so. It is ROADMAP.md row 10's own
"the row's remainder", and the sentence a page wants is the unit a summary, a
reading-time estimate or a spell-checker steps by — none of which could ask.

## What was wrong

`read_segmenter_granularity` in `src/js/BuiltinsIntl.cpp` accepted `grapheme`
and `word` and threw for `sentence`; `segment()` chose between
`grapheme_bounds` and `word_bounds` and had no third branch. Nothing in the
tree segmented a sentence: `src/render/` had the word and grapheme walks and no
`Sentence_Break` data at all.

## What changed

- **`tests/sentence/`** — Unicode's two files, gzipped byte for byte as
  published: `SentenceBreakProperty.txt.gz` (2,930 ranges, the fourteen UAX #29
  classes) and `SentenceBreakTest.txt.gz` (512 cases, each with a `÷` where a
  sentence starts and the rule named in its comment). `tests/sentence/README.md`
  records the pin: `unicode-org/unicodetools` at `243a758f24ad`, the 17.0.0 UCD.
- **`tools/gen_sentence_break_tables.py`** — reads the property file and writes
  `include/litebird/render/SentenceBreakTables.hpp` (2,930 sorted ranges, binary
  searched). The *property* is transcribed and the *rules* are measured: unlike
  the word table next door, which is probed out of Node, `Extend` and `Format`
  are invisible to a boundary by SB5, so a probe that asks "did a break happen
  here?" cannot tell `U+0301` from `U+0000`.
- **`src/render/SentenceBounds.cpp`** — rules SB1 to SB11 over the UTF-16 text:
  SB3's `CR × LF`, SB4's break after a paragraph separator, SB5's invisible
  `Extend`/`Format` (which later rules read past, as WB4 does for words), SB6's
  `ATerm × Numeric`, SB7's `(Upper|Lower) ATerm × Upper`, SB8's look-ahead for a
  lower-case letter, SB8a/SB9/SB10's `SATerm Close* Sp*` run, SB11's break, and
  SB998's no-break.
- **`src/js/BuiltinsIntl.cpp`** — `sentence` accepted by
  `read_segmenter_granularity`, and `segment()` routing to `sentence_bounds`;
  the data object for `sentence` carries no `isWordLike`, which ECMA-402 places
  on `word` alone.
- **`tools/conformance/sentence_check.cpp`** and `make sentence-conformance` —
  Unicode's own 512 cases, run against the rules and the table, the way
  `make bidi-conformance` runs BidiTest.txt.
- **`tools/conformance/verify_intl_segmenter.py`** and
  `make verify-intl-segmenter` — a 40-string corpus asked of Node v22.22.3
  (ICU 78.2, Unicode 17.0) and of the engine in all three granularities, so the
  sentence rules are held against real ICU on abbreviations, quotes, ellipses,
  decimals, RTL, CJK and word joiners, and the word and grapheme boundaries
  cannot move unnoticed. Two word rows (Han/Kana and Hangul) are *listed* in the
  tool with their reason — ICU's dictionary — and the tool fails if a listed row
  starts to agree.

## How it was verified

- `make sentence-conformance`: **512/512 cases, 1,164 boundaries, PASS**
  (before the rules were finished it read 8/512, then 483/512, then 494/512,
  then 512/512; each step was a rule read wrongly, and the file's own comments
  named it).
- `make verify-intl-segmenter`: **sentence 40/40, word 38/40 (2 listed),
  grapheme 40/40** agree with Node v22.22.3.
- `tests/suites/1578-intl-segmenter-segments-sentences.cpp`: 35 recorded
  Node answers, `1 suite(s) passed`; red first (with `sentence` refused again
  the script stops at the first `Intl.Segmenter`, and the line count fails).
- `make -j2 test`: all 1350 suites passed, plus the 114 cross-origin checks.
- `python3 tools/ci/check_suites.py`, `check_docs.py --base origin/main`,
  `check_numbers.py`: no failures.

## What is still open

- ICU's dictionary segmentation for Han, Hiragana and Hangul words is still
  absent (Phase 1551's remainder, and the two listed rows above). Sentences do
  not need it: a CJK full stop is `STerm` and a sentence ends there whether or
  not a word does.
- `Intl.Segmenter` resolves `'en'` to `'en-US'` where ICU answers `'en'`; that is
  the locale negotiation of task 1311, not this phase, and the differential
  compares boundaries rather than tags for that reason.
- `Segmenter` is a live object in the engine's sense only as far as ECMA-402
  asks: `segment` materialises the whole text's boundaries at the call, so a
  million-character text costs one pass when the call is made rather than one
  sentence at a time.
