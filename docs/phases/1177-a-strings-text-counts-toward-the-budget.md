# Phase 1177 — A string's text counts toward the collector's budget

- **Finding:** [1177 — The text was not a cell](../findings/1177-the-text-was-not-a-cell.md)
- **Task:** [An array's places are not counted by the collector's threshold](../tasks/1051-an-array-s-places-are-not-counted-by-the-collector.md) (row 1051)
- **Suite:** `tests/suites/1177-a-strings-text-counts-toward-the-budget.cpp`
- **Pull request:** `#1177`
- **Date:** 2026-12-16

## What the row asked

Row 1051 named four kinds of storage the automatic collector could not see. The
array's element vector was Phases 1051 and 1091, the property map was Phase 1165,
and that phase's finding wrote down what it had measured about the third:
strings thrown away one at a time do not starve — 20,000 of 100,000 characters
peak at 13.1 MB on both builds, freed as the next is made — so the case to
grade is a page that **retains** a batch and drops it. This phase measured that
case, and it starves to death.

## What changed (`src/js/JsString.cpp`)

One line in `JsString::allocate`, the single place a string's `Buffer` is made:

```cpp
heap_account_spill(sizeof(Buffer) + capacity_units * elem_size);
```

It is Phase 1165's door into the per-agent byte budget — itself Phase 1091's —
so there is still one counter, one arming path and one mutex, and the kilobyte
batching that keeps a property insert off the lock serves a short-string loop
the same way.

Nothing else moves: the buffer stays reference-counted and is freed with its last
handle, a collection is still only *requested* here and served at a safe point,
`gc()` is unchanged, and no answer changes.

One test build has no heap to report to: `make tsan` builds `JsString.cpp`
against `tests/js_string_stress_main.cpp` alone, so the sanitizers can have the
string type without the engine. That file stood in for the one function
`JsString` called outside itself (the RangeError for a string too long) and now
stands in for this report too, as a no-op — the tests are of the string type,
not of the collector. The thread-sanitizer and address-sanitizer binaries link
and pass.

## Bite proof

The suite's bite is a count the engine gives script, not a timing: one loop of
twenty rounds of twenty values, once over 100 KB strings and once over numbers.

| | strings | numbers |
| :--- | :--- | :--- |
| `main` at `ad47f92` | 1 | 1 |
| this head | **3** | 1 |

Forty megabytes of text is over the sixteen-megabyte budget and four hundred
numbers are not, so the same loop asks for two more collections when the values
are strings and for none when they are numbers. The suite's other thirteen lines
are the answers that must not move — thirteen lines of string behaviour at the
edges: a 100,000-character string's length and ends, `repeat`, `at`,
`codePointAt`, `é` and an emoji, `normalize`, `STRASSE`, the Turkish `İ`,
`split` on a string and on a regular expression, `replace`/`replaceAll`, the
three trims, concatenation with `null`/`undefined`, comparison and
`localeCompare`, `JSON` with a quote and a newline, a thousand `+=`, a template
literal, `String.raw`, five searching methods and `padStart`/`padEnd` — and they
are Node v22.22.3's and Chromium 158's line for line.

The page the row was about, and what it does now:

| the page | `main` `ad47f92` | this head |
| :--- | :--- | :--- |
| 200 rounds × 1,000 × 100 KB | **killed, 3.88 GB** | 119 MB, 55 s, 2,382 collections |
| 50 rounds × 400 × 200 KB | **killed, 3.88 GB** | 108 MB, 10.7 s, 240 collections |
| 300,000 short strings | 241–395 ms | 254–292 ms (no cost) |

```text
make test                      all 1057 engine test suites passed; cross-origin suite 114 checks, 0 failures
make suite (this one)          passed
make -j2 asan-suite (this one) passed (ASan + UBSan)
make js-conformance            1,154/1,158 before and after
```

## What it costs

Collections, and only in the pages that earn them: a hundred megabytes of string
garbage between the real work is collected about six times a round, because the
budget is sixteen megabytes and a round is a hundred. The suite's own page of
forty megabytes collects three times where `main` collected never. A loop of
short strings pays nothing measurable, and a page that keeps its strings alive
pays nothing at all — nothing live can be collected.

## What is still open

Row 1051 stays open for **hole bitmaps** and a **deque's** overhead, both small
beside the three kinds of storage now counted, and for the shape of the budget
itself: it is an estimate and not a cap, and a collection waits for a safe point.

## Files

`src/js/JsString.cpp` (`JsString::allocate`),
`tests/js_string_stress_main.cpp` (the stand-in for the report),
`tests/suites/1177-a-strings-text-counts-toward-the-budget.cpp`,
`docs/tasks/1051-an-array-s-places-are-not-counted-by-the-collector.md`
