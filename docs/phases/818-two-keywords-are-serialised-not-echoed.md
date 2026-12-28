# Phase 818 — two keywords are serialised, not echoed

A computed style is not the text a page wrote. CSSOM §6.2 says how each kind of
value is serialised — a keyword lower case, a string with `"` and an escape —
and Phase 806's differential grades this engine's answers against jsdom 31.0.0's
cssstyle and Chromium 158.0.0 where the two of them agree, so the difference
between "what was written" and "what is computed" is measurable there. Two
properties were on the wrong side of it, and they are the sixth of the eight
causes finding 806 named:

```
                             both references      this engine, before
text-rendering: GeometricPrecision   geometricprecision   GeometricPrecision
text-rendering: optimizeSpeed        optimizespeed        optimizeSpeed
quotes: '«' '»'                      "«" "»"              '«' '»'
```

Twelve answers of the ledger — ten of `text-rendering` and two of `quotes` (the
same element asked two ways) — and one cause: **neither
property had a rule in `property_rules()`, so both fell to `ValueKind::Any`,
which stores the text as written and hands it back.** Phase 235 gave twenty-
seven keyword properties a grammar for exactly this reason; these two were not
in that list.

## What was changed

`text-rendering` gets `ValueKind::Keyword`, and its four keywords — `auto`,
`optimizeSpeed`, `optimizeLegibility`, `geometricPrecision` (SVG 2 §11.3) — go
into the parser's keyword table, so a fifth one is now refused at the door
rather than stored. `quotes` gets a normaliser of its own: `none`, or an even
number of strings, each written out with `"` and a `"` inside escaped, which is
`JSON.stringify`'s way of writing a string and the way both references answer.
An odd number of strings is not a declaration, and neither is `auto`: the
initial value is answered for an element that declares nothing, which is not
the same as a page being allowed to declare it.

## What was measured

The lane is the measurement, and it moved exactly as far as the twelve lines it
was meant to:

```
                        disagreements of 2646 graded answers
before                  193
after                   181
stale lines reported     12   (all twelve, and no other)
regressions               0
```

`tests/computed/ledger.txt` is a debt that may only fall, so those twelve lines
are deleted and the run is exact against the rest. The suite
`tests/suites/818-two-keywords-are-serialised-not-echoed.cpp` holds what the
ledger cannot: that the fix is a grammar and not a special case — a bogus
`text-rendering` and a `quotes` with one string are refused, `none` and the
initial values are still answered, and both properties still inherit, the
child's computed value being the parent's canonicalised one rather than the
keyword or the parent's spelling.

## What is not here

The other seven causes of finding 806 are other rows of the table, and two of
them — a zero length read back `0`, and a logical property with no physical
partner — are being worked in pull requests of their own while this one was
written. The rest of this property's family is untouched: `text-rendering` is
still not consulted by the renderer (the engine does not select glyph-shaping
features by it), and this phase changes what the property *answers*, not what
it does.
