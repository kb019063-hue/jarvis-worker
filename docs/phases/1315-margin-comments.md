# Phase 1315 — comments separate concrete margin components

## What was wrong

The [declaration-list task](../tasks/847-a-declaration-list-parsed-and-serialised.md)
recorded `margin: 1px/**/2px/**/3px/**/4px` as a reference-agreed failure.
On base `85b18812ebc906656fc9416cace8c8a724025f41`, cssText, raw style attributes
and script writes reject it. A closed rule already accepts it: its earlier
sheet scanner replaces comments with spaces, while the inline declaration
scanner deletes them and joins the dimensions.

jsdom 31.0.0 and Chromium 158.0.0 both accept the four values and serialize
`margin: 1px 2px 3px 4px;`. The same issue affects two/three components,
percentages, auto, negative margins and a closed calculation beside a comment.
Deleting `1/**/px` instead produces a false dimension and accepts invalid input.

## What changed

`margin_comment_separators` recovers **top-level concrete margin** separators
from the value's source. It runs before escape decoding at two existing doors:
`parse_declarations`, before its priority/value processing, and the script
setter, before its existing decoder. The ordinary shorthand expansion then
validates and stores the same longhands it already handles for spaced values.

The scanner respects strings, escapes and balanced blocks. Two spaces are
inserted for a real comment: one may terminate an adjacent hexadecimal escape,
and the other still separates the next component after decoding. Escaped
slashes/asterisks are not reclassified as source comments. An unfinished
comment consumes through EOF, as the declaration scanner already does.

Comments **inside** functions/blocks and values holding a pending `var()` are
left on their existing paths. This avoids manufacturing the whitespace that
calc's binary operators require and avoids rewriting deferred token streams.
This is not a general CSS tokenizer change, nor a replacement of the shared
comment helpers. Closed-sheet scanning remains a separate source boundary.

The first trial exposed four losses with `inherit/**/initial`: splitting the
new components exposed the old margin expansion's acceptance of a CSS-wide
keyword as just one side. Margin expansion now rejects a global keyword beside
another component, reusing the already normalized spelling. The whole-value
keyword path is unchanged. The completed trial has **zero losses**.

## Tests and browser trial

`tests/suites/1315-a-margin-comment-separates-components.cpp` pins **157 margin
snapshots**, **five replacement checks** and a quoted-comment control. It covers
one through four values, repeated values, auto, negatives, percentages, zero,
leading/trailing/consecutive comments, punctuation inside comments, invalid
counts/units/numbers/keywords, priorities and hex escapes. It measures cssText,
attributes, rule blocks, setProperty and IDL writes. Invalid setter inputs leave
a previous margin intact; a valid important replacement writes all four sides.

The suite does not pin known wrong boundary answers. Its explicit omissions
are retained in the independent fixture
`tests/computed/1315-comment-separated-margin.{html,js}`, including other
properties and custom values. Each answer is one declaration collection,
not an aggregate of unrelated cases. The fixture has **204 snapshots**;
**both references agree on every expectation**.

Base and fixed browser comparison (no standard exceptions):

```
# Put the saved base executable at $WATCH_STATE/pm/litebird;
# TRY_LOT names this branch's built executable.
bash tools/watch/try.sh tests/computed/1315-comment-separated-margin
1315-comment-separated-margin: 204 lines; differ from the browser: main 105, with it 27; mended 78, LOST 0
```

The same program was run through `tools/conformance/jsdom_run.mjs`; all 204
Chromium/jsdom answers agree, and the fixed engine matches 177. The remaining
27 are documented below, not installed as expected debt in a lane.
Implementation `2654890` and the normalized-keyword guard optimization
`7119c3e` give the same completed browser result; cost figures below use
`7119c3e`.

```
make suite SUITE=a_margin_comment_separates_components
one_suite: 1 suite(s) passed, each alone: a_margin_comment_separates_components
```

With only `src/js/DomStyleBindings.cpp` temporarily restored from base
`85b1881`, the new suite fails on its first four-value cssText assertion
(signal 6; make status 2). Restoring the fix and rebuilding makes it pass.

## Regression checks

`make -j2 test`: **all 1,160 engine suites pass**, plus **114 cross-origin
checks, zero failures**.

Existing differential lanes pass with unchanged ledgers, each reporting zero
disagreements, unanswered questions and refusals:

| target | graded | excluded |
| --- | ---: | ---: |
| `make diff-declarations` | 5,930 | 195 |
| `make diff-style-api` | 4,340 | 73 |
| `make diff-rules` | 7,706 | 0 |
| `make diff-computed` | 2,646 | 36 |
| `make diff-collections` | 14,012 | 0 |

Other plain checks pass: HTML tree construction 1,973/1,973; JS 1,154/1,158
(the existing four failures); DOM 678/678; URL 1,188/1,188; XML 1,718/1,718;
WPT 9,570/9,824 (only the 254 listed failures). `make diff-trees` passes four
1,500-page runs. `make diff-xml` with lxml passes 4,000 documents with zero
differences and 3,000 round trips with zero losses. No floor, expectation
ledger or README suite-count edit.

Full sanitizer/deep/fuzz validation remains the landing lot's CI. Only this
phase's own isolated sanitizer suite is attempted locally.

## Cost

Measured alone before the sanitizer build, at `7119c3e`, against two separate
runs of the saved base `85b1881` executable. Each case is three batches of
5,000 operations, clearing the style and calling `gc()` before each batch;
elapsed milliseconds use `Date.now()`:

| case | main A ms | main B ms | fixed ms | sum A/B → fixed |
| --- | --- | --- | --- | --- |
| plain margin cssText | 67/63/63 | 50/50/63 | 62/61/65 | 25,000 → 25,000 |
| commented margin cssText | 39/32/28 | 43/32/40 | 66/55/50 | 5,000 → 25,000 |
| plain margin IDL write | 28/27/32 | 36/60/38 | 43/41/36 | 20,000 → 20,000 |

The parse inputs are `margin:1px 2px; color:red;` and
`margin:1px/**/2px; color:red;`; each iteration assigns cssText and sums
`style.length`. The IDL loop assigns `style.margin = '1px 2px'` and sums the
same length. The commented case now performs four longhand writes instead of
rejecting the margin, so its extra work is intentional, not an equal-work
speed comparison. The base differs substantially from itself in these short
runs (notably 28/27/32 versus 36/60/38 for IDL); no general speed improvement
or tight percentage bound is claimed. The no-comment path does an early
substring check; the keyword guard reuses normalized strings instead of
lowercasing the components a second time.

## Still open

The parent task stays open for custom-property block boundaries and the
[new comment-token task](../tasks/1315-comment-token-boundaries.md).
The fixture's **27 remaining differences** are:

- five nested-math-comment snapshots (four valid inline/script failures,
  one closed-rule false acceptance);
- two closed-rule hex-escape boundaries whose comment was replaced before
  this declaration parser sees the source;
- two script EOF-calculation cases with a leading comment;
- five pending-margin token-stream/index snapshots (covered-longhand
  enumeration is already in the original duplicate-order task);
- three padding and three border-width shorthand snapshots;
- two color and two width token-fusion snapshots;
- three custom-property comment-token-stream snapshots.

None was newly lost. Phase 1278 independently fixed repeated custom-property
collection order; Phase 1315 does not take credit for that work or change its
pending-substitution representation.
