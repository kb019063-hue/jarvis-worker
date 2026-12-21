# Phase 1296 — `word-wrap` is the `overflow-wrap` declaration

## What was wrong

The [alias task](../tasks/1278-word-wrap-and-overflow-wrap-have-separate-slots.md)
was still reproducible on main `2b9a8acdf182137ea7c04eea8f82d01a7221969d`.
CSS Text defines `word-wrap` as a legacy name for `overflow-wrap`, but this
engine stored them as different declarations. Parsing
`overflow-wrap:normal; color:red; word-wrap:break-word; height:20px;`
listed both names and preserved the earlier canonical value. Both jsdom
31.0.0 and Chromium 158.0.0 list `color,overflow-wrap,height`, with the winning
value `break-word` readable through both names.

The same split affected `getPropertyValue`, priorities, IDL properties and
removal: writing one name did not change the other's slot. `word-wrap` also
missed `overflow-wrap`'s keyword validation. Computed reads could report two
different values for what should be one property, including its inherited
value.

## What changed

One entry in `canonical_css_property` maps `word-wrap` to `overflow-wrap`.
This is the existing canonicalization point for parsed declaration names,
CSSOM method arguments and camel-case script property names; it also feeds
computed reads. No new alias mechanism or per-door special case is needed.

This routes both spellings to the same storage, validation and priority
logic. Phase 1278's completed-parse ordering still decides where a duplicate's
winning occurrence appears, and direct script replacements still keep their
slot. Custom-property names and unrelated prefixed properties remain distinct.
The renderer and its existing handling of both names are not changed.

The new suite is
`tests/suites/1296-word-wrap-is-the-overflow-wrap-declaration.cpp`.
Its expected snapshots were measured in both references. It checks twelve
parse patterns at cssText, raw style attributes and ordinary rule blocks;
nine script writes starting from either name; four removal combinations;
custom/prefixed controls; rule mutation/reparse; and seven computed values at
inline/rule doors, plus inheritance and a child's override.

The independent browser fixture is
`tests/computed/1296-word-wrap-alias.{html,js}`. Each answer is one declaration
collection or one computed-value pair, not a bundle of unrelated cases.
All 77 answers agree between the references, including the priority cases
used here; no priority list-order disagreement or standard exception is hidden.

## Verification

Base: `2b9a8acdf182137ea7c04eea8f82d01a7221969d`; initial fixed measurements:
implementation commit `ef036f3ba` (the same alias entry throughout).
After merging main `0434ed303` (Phase 1289's calc work) as `f4aab27ca`, the
browser/jsdom probes, full plain checks and focused sanitizer suite were
repeated and passed. The browser trial's baseline stays the saved `2b9a8ac`
binary. References: jsdom 31.0.0 and Chromium 158.0.0.

```
python3 tools/conformance/compare_with_jsdom.py \
  tests/computed/1296-word-wrap-alias.html tests/computed/1296-word-wrap-alias.js
77 lines, 77 the same
```

For the browser trial, put the saved base binary at `$WATCH_STATE/pm/litebird`
and set `TRY_LOT` to the fixed executable:

```
bash tools/watch/try.sh tests/computed/1296-word-wrap-alias
1296-word-wrap-alias: 77 lines; differ from the browser: main 73, with it 0; mended 73, LOST 0
```

No browser exception file or changed ledger is involved. The base gives the
same 73 differences against jsdom. Four already-correct controls remain right.

```
make suite SUITE=word_wrap_is_the_overflow_wrap_declaration
one_suite: 1 suite(s) passed, each alone: word_wrap_is_the_overflow_wrap_declaration
```

Temporarily restoring only `src/js/DomStyleBindings.cpp` from the base makes
that new suite fail on its first alias parse assertion (signal 6, make status
2). Restoring the fixed file and rebuilding makes it pass again.

`make -j2 test`: **all 1,152 engine suites pass** after the main merge (1,151
before it), plus **114 cross-origin checks, zero failures**. This includes the
previous duplicate-order suite and existing priority/prefixed-alias regressions.

Existing differential lanes pass unchanged ledgers, each with zero
disagreements, unanswered questions and refusals:

| target | graded | excluded |
| --- | ---: | ---: |
| `make diff-declarations` | 5,937 | 188 |
| `make diff-style-api` | 4,340 | 73 |
| `make diff-rules` | 7,706 | 0 |
| `make diff-computed` | 2,646 | 36 |
| `make diff-collections` | 14,012 | 0 |

The remaining plain checks also pass: HTML tree construction 1,973/1,973;
JS 1,154/1,158 (the existing four failures); DOM 678/678; URL 1,188/1,188;
XML 1,718/1,718; WPT 9,570/9,824 (only the 254 listed failures).
`make diff-trees` passes four 1,500-page runs. `make diff-xml` with lxml passes
4,000 documents with zero differences and 3,000 round trips with zero losses.
The focused sanitizer suite also passes:

```
make -j2 asan-suite SUITE=word_wrap_is_the_overflow_wrap_declaration
one_suite: 1 suite(s) passed, each alone: word_wrap_is_the_overflow_wrap_declaration
```

The initial sanitizer build used one compile job to limit memory; it continued
after the command's time limit, was monitored to completion, and passed the
suite. The command above then completed with status 0 on the built objects.
Full sanitizer/deep/fuzz checks remain the landing lot's CI, not local claims.
No suite-count, floor or expectation-ledger edits.

## Cost

Measured alone, before starting the sanitizer build: two separate runs of the
same base binary as controls and one run of the fixed binary. Three batches of
5,000 operations per case, clearing the style and calling `gc()` before each,
with `Date.now()` elapsed milliseconds:

| case | main A ms | main B ms | fixed ms | sum per batch |
| --- | --- | --- | --- | ---: |
| canonical cssText parse | 65/62/56 | 56/57/55 | 54/67/88 | 20,000 |
| alias cssText parse | 54/54/55 | 53/54/56 | 54/55/54 | 20,000 |
| alias IDL write/read | 24/24/24 | 22/23/22 | 23/24/28 | 40,000 |

The canonical parse input is `width:10px; color:red; overflow-wrap:normal;
height:20px;`; the alias case substitutes `word-wrap`. Each iteration assigns
cssText and sums `style.length`. The IDL loop alternates `s.wordWrap` between
`normal` and `break-word` and sums `s.wordWrap.length`.
The fixed canonical parse has a noisy 88 ms batch; these short timings are not
a general speed claim. Aliasing adds one table entry, not a new traversal or
allocation per read. The alias parse no longer bypasses keyword validation.

## Still open

Nothing in this narrow alias task. Priority-list ordering across normal and
important declarations and pending-variable shorthand indexing remain in the
[original duplicate-order task](../tasks/1256-duplicate-declarations-keep-their-first-index.md).
No general property-alias audit or text-wrapping layout change is claimed.
