# Finding 818 — a computed style was the text the page wrote

Status: **closed by Phase 818**. Two properties of `getComputedStyle` answered
the author's spelling instead of the computed value: `text-rendering` came back
`geometricPrecision` where both references answer `geometricprecision`, and
`quotes` came back `'«' '»'` where both answer `"«" "»"`. Cause 5 of finding
806's eight, and the twelve answers of the ledger's 193 that this takes away.

## What was wrong

`normalize_value()` in `src/js/DomStyleBindings.cpp` looks a property up in
`property_rules()`; a property with no rule falls to `ValueKind::Any`, whose
answer is the text as written. Neither `text-rendering` nor `quotes` had a rule,
so both were stored verbatim and handed back by `getComputedStyle`.

That is two separate mistakes wearing one symptom:

- **A keyword's computed value is lower case.** CSSOM §6.2 serialises a
  keyword as its canonical form, and CSS keywords are ASCII case-insensitive,
  so `GeometricPrecision` and `geometricprecision` are one declaration with one
  computed value. Echoing the spelling made the answer depend on how the author
  typed it.
- **A string's computed value is written with `"`.** CSSOM §6.2 serialises a
  string the way `JSON.stringify` writes one, whatever quote the author chose.
  `'«' '»'` and `"«" "»"` are the same four-list; the engine answered one with
  the other's spelling.

## What it cost, and how it was measured

Twelve answers of the computed-style differential (12 of finding 806's 193), at
ten readings of `text-rendering` and two of `quotes`. The lane
(`make diff-computed`, in CI) moved from 193 disagreements to 181, the twelve
ledger lines went stale and were deleted, and **no other answer moved** — 0
regressions of 2,646 graded answers, which is the control that says the fix is
this cause and not a coincidence of spelling.

`tests/suites/818-two-keywords-are-serialised-not-echoed.cpp` holds the part
the ledger cannot: that the answer is now a grammar. A fifth `text-rendering`
keyword is refused rather than stored, a `quotes` with an odd number of strings
is refused, `auto` is answered as the initial value but is not a declaration any
more than it was, and both properties still inherit — the child's computed value
being the parent's canonicalised one, not the keyword and not the parent's
spelling.

## Where it came from

Phase 806 built the differential that could see this at all. Nothing else could:
the DOM corpus asks seven hand-written computed-style questions and the unit
suites asserted one expectation at a time, and every one of those expectations
had been written by reading the engine's own answer. A property the engine
echoes looks correct in a suite that echoes with it.

## What is not fixed

The rest of finding 806's causes are their own rows. Two of them — a zero length
read back `0`, and a logical property with no physical partner — were being
worked in other pull requests while this one was written, and the two properties
here still do nothing: `text-rendering` is answered by `getComputedStyle` and
consulted by no part of the renderer, which is a separate question about
glyph-shaping features that the engine does not select at all.
