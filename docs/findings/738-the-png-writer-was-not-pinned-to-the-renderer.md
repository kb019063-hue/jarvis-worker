# Finding 738 — the `--render-png` writer was not pinned to the renderer's pixels

**Phase:** [`docs/phases/738-the-render-png-contract.md`](../phases/738-the-render-png-contract.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md)
**Found by:** reading the task's "Still open" against Phase 704's suite, which
pins the same kind of contract for the interface its oracle reads

## What was wrong

The reftest oracle of Phase 714 grades a pair by painting the page and the
reference with the same binary through `--render-png <file>` and comparing the
pixels (`tools/reftests/run_reftests.py`). The harness reports a page it cannot
decode or that is not a PNG at all, so a writer that starts emitting something
else fails loudly. What it does not do, and what nothing did, is say that the
*pixels* the writer emits are the pixels the renderer painted. The path in
`src/main.cpp` is four steps — clear to white, render the display list into a
`BitmapRenderer`, copy the renderer's pixels into an `ImageData`,
`ImageDecoder::save_png` — and a bug in any of them, or in the decoder that
reads the file back, would show up as every pair in the corpus grading as a
mismatch, with no test naming the cause and no way to tell a writer bug from
an engine paint bug.

Phase 704's `tests/suites/704-the-layout-dump-the-reference-oracle-reads.cpp`
pinned the analogous contract for `--dump-layout`: the text the oracle parses
keeps its shape. The PNG half of the same argument was open.

## What the finding is

The gap, and the suite that closes it:
`tests/suites/738-the-render-png-contract.cpp` walks the four steps on a page
whose paint is not one colour, reads the file back, and requires every pixel
and the dimensions to be the renderer's own — end to end, against
`bmp.get_pixel`, with the `ImageData` the copy loop produced pinned beside it.
The in-memory `encode_png`/`decode_png` pair that `save_png` is built on is
pinned the same way, and a file that is not a PNG is pinned to fail to decode.
A planted red/blue swap in the copy loop fails the suite at the end-to-end
comparison, so the pin is a test and not a comment.

## What is still open

The writer's compression: an 800×600 page costs 1.9 MB of stored deflate to
write, because `src/net/Deflate.cpp` does not beat "store" at that size. That
is a cost of the oracle and not a correctness gap, and it is unpinned.
