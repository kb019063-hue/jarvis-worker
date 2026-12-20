# Phase 1278 — a completed parse follows its winning declarations

## What was wrong

The [duplicate index task](../tasks/1256-duplicate-declarations-keep-their-first-index.md)
was reproducible on main `b4492495ee7f87ec875dd8d818dc7a41ac3963f4`:

```javascript
var style = document.createElement('div').style;
style.cssText = 'width:10px; color:red; width:30px; height:20px;';
console.log(Array.from(style).join(','));
```

jsdom 31.0.0 and Chromium 158.0.0 both answer `color,width,height`; this engine
answered `width,color,height`. The value was right, but a parse reused the first
slot just as a script's direct replacement does. The same issue affected a
repeated identical value, custom properties and longhands expanded by shorthands.

## What changed

Each `Entry` already records `cascade_order`, updated when `Block::store` writes
it and restored when a later normal declaration loses to an earlier important
one. `Block::finish_parse_order` stable-sorts by that existing order once a parse
is complete. It runs after `apply_declarations` and after loading an ordinary
rule's declaration block. Font-face descriptor handling is unchanged.

No setter, value normalizer, importance winner, cascade counter, script update
or direct store semantics changes. A script's `setProperty` and DOM-property
writes still replace in place: they do not call the parse finalizer. Invalid
values never reach the store, so they do not move a surviving earlier entry.

The new suite asks ten patterns at all three parse doors: cssText, raw style
attribute, rule block. It holds normal/identical/multiple duplicates, custom
properties, logical versus physical names, invalid-later input and four
shorthand/longhand overlaps to the shared reference answers. Separate checks pin
importance's winning values and direct script replacement's position.

The independent browser fixture is committed as
`tests/computed/1278-declaration-order.{html,js}`. It includes the unresolved
priority, alias and pending-variable cases rather than hiding them. It has 22
inputs at three doors plus two script controls: 68 snapshots. It is not added
to a differential ledger as new expected debt.

## Verification

Base binary: main `b449249`, saved as `build/litebird-main-b449249`; fixed binary:
that base plus this PR's parse finalizer. References: jsdom 31.0.0, Chromium
158.0.0. A direct three-implementation probe establishes the ten suite patterns;
priority-order questions are not graded as reference agreements. With only
`src/js/DomStyleBindings.cpp` temporarily restored from that base, the new suite
fails on its first normal-duplicate assertion (signal 6, `make` status 2).
Restoring the fix and rebuilding makes it pass. The existing suite 879,
`a_later_normal_declaration_does_not_replace_an_important_one_in_a_block`,
also passes unchanged.

```
make suite SUITE=a_parsed_duplicate_occupies_its_winning_position
one_suite: 1 suite(s) passed, each alone: a_parsed_duplicate_occupies_its_winning_position

make -j2 test
All 1139 engine test suites passed successfully!
Cross-origin Window/Location and MessageChannel suite: 114 checks, 0 failure(s).
```

For the browser fixture, put main's binary at `$WATCH_STATE/pm/litebird`, set
`TRY_LOT` to the fixed binary, copy the fixture pair to a scratch NAME and run:

```
bash tools/watch/try.sh NAME
trial: 68 lines; differ from the browser: main 64, with it 37; mended 27, LOST 0
```

The 27 mended snapshots are nine previously wrong normal-declaration patterns
at three doors. The invalid-later pattern and script controls lose nothing.
The 37 remaining differences are priority ordering, aliasing and pending-shorthand
index representation, as described below. No `standard` exceptions were used.

Existing differential lanes pass with their unchanged ledgers:

| target | graded | excluded | disagreements |
| --- | ---: | ---: | ---: |
| `make diff-declarations` | 5,937 | 188 | 0 |
| `make diff-style-api` | 4,340 | 73 | 0 |
| `make diff-rules` | 7,706 | 0 | 0 |
| `make diff-computed` | 2,646 | 36 | 0 |
| `make diff-collections` | 14,012 | 0 | 0 |

All also report zero unanswered/refusals. Plain-build checks pass: HTML
1,973/1,973, JS 1,154/1,158 (the existing four failures), DOM 678/678, URL
1,188/1,188, XML 1,718/1,718 and WPT 9,570/9,824 (only the 254 listed failures).
`make diff-trees` passes four 1,500-page runs; `make diff-xml` with lxml passes
4,000 documents with zero differences and 3,000 round trips with zero losses.
The isolated `make -j2 asan-suite
SUITE=tests/suites/1278-a-parsed-duplicate-occupies-its-winning-position.cpp`
attempt did not reach the test: `cc1plus` was killed compiling
`build-asan/js/DomStyleBindings.o` (make status 2). This is not a sanitizer
pass; full sanitizer/deep/fuzz validation remains the landing lot's CI.
No README suite count, floor or ledger entry changes.

## Cost

Alone on the machine, three batches of 2,000 cssText parses per case, GC before
each batch; each base control is a separate run of the same main binary:

| case | main A ms | main B ms | fixed ms | sum per batch |
| --- | --- | --- | --- | ---: |
| five distinct longhands | 29/28/25 | 30/26/27 | 28/27/27 | 10,000 |
| duplicate width/color | 28/28/25 | 24/25/25 | 26/42/26 | 6,000 |
| shorthand/longhand overlap | 30/30/30 | 29/29/29 | 30/31/32 | 12,000 |

Inputs are respectively `width:10px; height:20px; color:red; opacity:0.5;
display:block;`, `width:10px; height:20px; color:red; width:30px; color:blue;`
and `margin-top:1px; color:red; margin:2px; height:20px; margin-left:3px;`.
Each loop assigns `style.cssText = input` and sums `style.length`, measuring
with `Date.now()`. This is a small parser microbenchmark with visible run noise
(the fixed duplicate case has a 42 ms outlier), not a general speed claim.
The finalizer adds one sort per completed parse, not per declaration or script
property read.

## Still open

The task row stays open. Chromium's normal-before-important list partition and
jsdom's source-relative important positions disagree; this change does not
choose a new partition rule. Importance's values remain protected. Pending
`margin:var(...)` still lacks the covered-longhand index representation, a
separate problem from ordering concrete entries.

The probe also found `word-wrap` and `overflow-wrap` treated as different
properties. That is recorded as a new
[alias task](../tasks/1278-word-wrap-and-overflow-wrap-have-separate-slots.md),
not fixed by changing parsing order in passing.
