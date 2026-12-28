# Phase 738 — the `--render-png` contract gets a unit suite

**Finding:** [`docs/findings/738-the-png-writer-was-not-pinned-to-the-renderer.md`](../findings/738-the-png-writer-was-not-pinned-to-the-renderer.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md),
the `--render-png` contract bullet of its "Still open"

## What landed

| file | |
| :--- | :--- |
| `tests/suites/738-the-render-png-contract.cpp` | one suite: the renderer's pixels through `save_png` and back, the in-memory encode/decode pair, and a file that is not a PNG |

No engine file changed. The contract was unpinned, not broken: the writer
already emits the renderer's pixels, and nothing said so.

## What changed

`tools/reftests/run_reftests.py` grades a reftest pair by painting the page and
the reference with the same binary through `--render-png <file>` and requiring
the pixels to agree (or to part, for `rel="mismatch"`). The harness reports a
page it cannot decode or that is not a PNG at all, so a writer that starts
emitting something else fails loudly — but nothing pinned that the *pixels*
the writer emits are the pixels the renderer painted, which is what Phase 704's
`tests/suites/704-the-layout-dump-the-reference-oracle-reads.cpp` did for
`--dump-layout`, the interface its oracle reads. A channel swap, a row/column
transposition, an alpha dropped on the way in or out, or a writer that emits a
blank canvas of the right size would all grade every pair as a mismatch, with
no test naming the cause and no way to tell a writer bug from an engine bug.

The suite walks `src/main.cpp`'s `--render-png` path step for step — clear to
white, render the display list into a `BitmapRenderer`, copy the renderer's
pixels into an `ImageData`, `ImageDecoder::save_png` to a file — on a page
whose paint is not one colour (red, blue and green blocks, a gradient that
changes along x, white background), then `ImageDecoder::decode_file` reads the
file back and every pixel and the dimensions are required to be the renderer's
own, pinned end to end against `bmp.get_pixel` with the `ImageData` the copy
loop produced pinned beside it. The in-memory `encode_png`/`decode_png` pair
that `save_png` is built on is pinned the same way, and a file that is not a
PNG is pinned to fail to decode — the other half of the harness's contract,
which was reported but never tested.

## How it was verified

```
$ make suite SUITE=tests/suites/738-the-render-png-contract.cpp
Running test: the_render_png_contract_writes_the_renderer_s_pixels... PASSED
one_suite: 1 suite(s) passed, each alone: the_render_png_contract_writes_the_renderer_s_pixels

$ make -j2 asan-suite SUITE=tests/suites/738-the-render-png-contract.cpp
Running test: the_render_png_contract_writes_the_renderer_s_pixels... PASSED
one_suite: 1 suite(s) passed, each alone: the_render_png_contract_writes_the_renderer_s_pixels
```

The suite is not green by luck: a planted red/blue swap in the copy loop —
the kind of writer bug the contract exists to catch — fails it at the
end-to-end comparison (`decoded->pixels[at] == bmp.get_pixel(x, y).to_argb()`),
and the premise assertions require the renderer to have painted all four
colours before the round trip is trusted.

## What is still open

The rest of the task's row: the 139 named and unread pairs, the corpus's four
`rel="mismatch"` pairs being few, the CSS areas that are not vendored, the
`animations/`, `hidpi/`, `parsing/` and `crashtests/` questions, and the
observation that an 800×600 page costs 1.9 MB of stored deflate to write
(`src/net/Deflate.cpp` does not beat "store" at that size), which this phase
pins no bound on.
