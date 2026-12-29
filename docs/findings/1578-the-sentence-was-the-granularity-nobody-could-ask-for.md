# The sentence was the granularity nobody could ask for

**Finding 1578** — `Intl.Segmenter` had two of ECMA-402's three granularities,
and the third was refused by name for four phases.

## What I expected

That `sentence` would be the word walk with a different table: UAX #29 lists
its classes beside the word ones, and the engine already had the machinery —
a `Sentence_Break` property file instead of a probe, thirteen rules instead of
sixteen, and a routing branch.

## What it was

Three things the word walk does not have.

**The rules look ahead, and they look back past characters that never appear
in the classes.** SB8 is `ATerm Close* Sp* × (¬(OLetter|Upper|Lower|ParaSep|
SATerm))* Lower`: a full stop is not a sentence end if a lower-case letter is
the next letter that is not a space, a close, a number or another terminator.
That is why `a.b` and `e.g. this` have no boundary in them while `A. B` has one,
and it is why the engine needs the whole run `SATerm Close* Sp*` kept in a small
state machine rather than the single previous character the word rules read.

**`Extend` and `Format` are invisible, and that is not the same as ignorable.**
SB5 says no break *before* them, and every rule after that reads past them: in
`etc.)\u0301 The`, the sentence ends after the combining mark, not before it.
Getting this wrong is what made my first implementation report 483 of Unicode's
512 cases: the run was being cut short by the mark, so SB11 never fired. The
fix is the one the word walk uses for WB4 — a `base[i]` index of the last
character that is neither — plus keeping the `SATerm` run advanced only over
those same characters.

**A class table cannot be probed out of a segmenter.** The word table is
`tools/gen_word_break_tables.py`, which puts every code point in sixteen
contexts and reads the fingerprint of Node's answers. That works because every
`Word_Break` class changes an answer. `Extend` and `Format` do not: a boundary
is never before one, so "did a break happen here?" gives `U+0301` and `U+0000`
the same answer, and `ATerm`/`STerm`/`Close`/`SContinue` differ only through
SB8a to SB11, which the probe contexts do not construct. So this table is
*transcribed*: Unicode publishes `Sentence_Break` as a property, and
`tests/sentence/SentenceBreakProperty.txt.gz` is that file, byte for byte at the
17.0.0 pin. The rules are what is measured — against Unicode's own
`SentenceBreakTest.txt` (512 cases, and the file names the deciding rule in
each line's comment, which is how each of my four wrong readings was found) and
against Node's ICU on forty strings of real text.

## What the probes were worth

- The conformance suite's own progress is the story: 8/512 while the checker's
  parser was wrong, then 423/512, 483/512, 492/512, 494/512, 512/512. Each step
  was one rule read wrongly, and the failing lines named it: SB8 applying only
  when the *next* character was one of its set (it is the character after the
  skipped run that matters), the `Extend`/`Format` cut above, and SB7's
  `(Upper|Lower) ATerm × Upper` needing the character before the terminator,
  which is also read past the invisibles.
- The differential found nothing in the sentence rules once they were right —
  40/40 on the first run — but it holds the two *other* granularities still:
  word 38/40 with ICU's Han/Kana and Hangul dictionary words listed, and
  grapheme 40/40. A change to the sentence walk cannot move a word boundary
  without this run saying so.
- `Intl.Segmenter('en')` answers `en-US` here and `en` in Node. That is task
  1311's locale negotiation, not this phase, and it is why the differential
  compares boundaries rather than locale tags.

## What is still open

- ICU's dictionary words for Han, Hiragana and Hangul (Phase 1551's remainder).
  Sentences are unaffected: a CJK full stop is `STerm`.
- `segment()` materialises every boundary at the call, so a long text costs one
  pass up front rather than one segment at a time — the iterator is over a
  vector, for all three granularities.
- `Intl.Segmenter` still resolves a bare `'en'` to `'en-US'`; the four locale
  patterns and their negotiation are task 1311's.
