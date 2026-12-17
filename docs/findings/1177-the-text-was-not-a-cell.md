# Finding 1177 — The text was not a cell

- **Phase:** [1177 — A string's text counts toward the collector's budget](../phases/1177-a-strings-text-counts-toward-the-budget.md)
- **Task:** [An array's places are not counted by the collector's threshold](../tasks/1051-an-array-s-places-are-not-counted-by-the-collector.md) (row 1051)
- **Suite:** `tests/suites/1177-a-strings-text-counts-toward-the-budget.cpp`
- **Date:** 2026-12-16

## Root cause

`JsString` keeps its text in a reference-counted `Buffer` — one
`::operator new(sizeof(Buffer) + capacity)` in `JsString::allocate` — and a
`JsValue` of type String is a handle to it plus an offset. The collector counts
**cells**: `Heap::allocate_object` is the one place a cell is made, and a
string's buffer is not made there. Phase 1091 gave an array's element vector a
byte budget and Phase 1165 gave a property map's entries one; the largest
storage of the three was still invisible.

So a page whose garbage is long strings told the collector almost nothing. Two
hundred rounds of a thousand 100,000-character strings — a hundred megabytes of
garbage a round, and **one thousand cells**, well under the 8,192-cell
threshold — is killed by the kernel at 3.9 GB on `main` at `ad47f92`:

```js
for (var r = 0; r < 200; r++) {
    var keep = [];
    for (var i = 0; i < 1000; i++) keep.push('x'.repeat(100000) + i);
}
```

```text
build/litebird  records / peak resident memory
main ad47f92      peakRSS=3884180KB rc=137  (killed)
main ad47f92      peakRSS=3885700KB rc=137  (killed, 200 KB variant, 50 rounds)
```

Phase 1165's finding said of strings that they "do not starve the way an array
does" — 20,000 strings of 100,000 characters thrown away one at a time peak at
13.1 MB on both builds, because each buffer is freed the moment the next is
made — and that "a string budget buys nothing a program can see until a page
*retains* them". That was the case to measure. It starves to death.

## The fix

`JsString::allocate` reports the block it is about to hand out:

```cpp
heap_account_spill(sizeof(Buffer) + capacity_units * elem_size);
```

`heap_account_spill` is Phase 1165's door into the per-agent byte budget, which
is Phase 1091's budget: one counter, one arming path, one mutex, and the
kilobyte batching that keeps a hot path off it (a string buffer, unlike a
property entry, is at least a cache line, but a page makes millions of short
ones, so the batch matters at least as much here).

Nothing else moves: the buffer is still reference-counted and freed when the
last handle goes; a collection is still only *requested* here and served at a
safe point; `gc()` is unchanged; and every answer a string gives is unchanged.

## Bite proof

The suite's first two lines are counts the engine gives script, not timings: the
same loop of twenty rounds of twenty values, once over 100 KB strings (forty
megabytes) and once over numbers.

| | strings | numbers |
| :--- | :--- | :--- |
| `main` at `ad47f92` | 1 | 1 |
| this head | **3** | 1 |

Forty megabytes of text is over the sixteen-megabyte budget; four hundred
numbers are not. The other thirteen lines are the answers that must not move —
the length and the edges of a 100,000-character string, `repeat`, `at`,
`codePointAt`, `é` and an emoji and their normalisation, `STRASSE`, the Turkish
`İ`, `split` on a string and on a regular expression, `replace`/`replaceAll`,
the three trims, concatenation with `null`, comparison and `localeCompare`,
`JSON` with a quote and a newline, a thousand `+=`, a template literal,
`String.raw`, five searching methods, and `padStart`/`padEnd` — and they are
Node v22.22.3's and Chromium 158's line for line.

Peak resident memory (`VmHWM`), one build directory, the same page:

| the page | `main` `ad47f92` | this head |
| :--- | :--- | :--- |
| 200 rounds × 1,000 × 100 KB (20 GB allocated) | **killed at 3.88 GB** | **119 MB**, 55 s, 2,382 collections |
| 50 rounds × 400 × 200 KB (4 GB allocated) | **killed at 3.88 GB** | **108 MB**, 10.7 s, 240 collections |
| 10 rounds × 100 × 100 KB | 101 MB, 342 ms, 1 collection | 38.6 MB, 283 ms, 7 collections |
| 300,000 short strings (`'abc' + i`) | 241–395 ms | 254–292 ms (no cost) |
| 20,000 × 100 KB thrown away one at a time | 13.1 MB | 13.1 MB (unchanged) |

`make test` passes all 1,057 suites and the cross-origin suite's 114 checks,
`make js-conformance` is 1,154/1,158 before and after, and this suite alone
passes under ASan and UBSan.

The cost is collections, and it is the budget's own arithmetic: a page
generating a hundred megabytes of string garbage between its real work is
collected about six times a round (2,382 collections over 200 rounds), because
the budget is sixteen megabytes and a round is a hundred. That is what being
bounded costs, and the alternative on `main` was the kernel's `SIGKILL`.

## What is still open

**Hole bitmaps** and a **deque's** overhead are the two kinds of storage row 1051
still names, and both are small beside an element vector, a property map or a
string's text: a hole bitmap is a bit a place. The budget stays an estimate, not
a cap: a collection waits for a safe point, and `gc()` is unchanged.
