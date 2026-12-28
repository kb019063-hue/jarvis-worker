# Phase 897: a transfer walk roots what only it held

Phase 897 closes row 34 (`docs/tasks/840-a-transferred-arraybuffer-stays-whole-after-thirty-five-computed-reads.md`):
after thirty-five computed-style reads on one document, a later
`postMessage` transfer on a `MessagePort` left its ArrayBuffer whole, and
suite 851 was the canary. The finding is
`docs/findings/897-a-collection-inside-a-transfer-walk-freed-what-only-it-held.md`.

## What changed

Three roots, all in `src/js/JsOps.cpp`, and no behaviour any reference
answers differently:

- **`MessagePortState::trace` marks the peer endpoint's object** — the pair
  keeps the pair. The channel object that makes `port1`/`port2` is a
  temporary in the shapes scripts (and suite 851) actually write
  (`new MessageChannel().port1`); before this phase a collection could free
  it, expire the `weak_ptr` peer, and make `postMessage` take its dead-peer
  early return — nothing sent, transfer list undetached, no throw.
- **`WalkRoots`** — a root provider over a walk's few values and its
  (growing) entry lists, addresses taken when the collector asks, so a list
  that grew since registration is rooted as it stands then. It is the shape
  of `describe_uncaught_value`'s `Root`, made for a walk.
- **`WalkRoots` installed where a walk runs script beside its locals**:
  `js_iterable_to_vector` (the window's and the language's list reader),
  `iterate_with` (the one loop over an iterator), `js_transfer_list_of` (the
  port's and the worker's list reader, in both branches — the installed
  snapshot runs getters too), and both `js_write_structured_clone`
  overloads (`value`, `sources`, `port_sources` across the writer's
  getters).

## How it was verified

The pin is `tests/suites/897-a-collection-inside-a-transfer-walk-keeps-the-list.cpp`:
one page, thirty-five computed-style reads, then two transfers on a
`MessagePort` in the same process — one list as an array, one as an iterator
whose first `next()` allocates twenty thousand objects so a collection is
served inside the walk, which is the trip the row describes.

- Before the fix the iterator transfer answered
  `no throw byteLength=8` — the row's symptom, reproducible on every run of
  the suite (the walk also lost `iterator`/`next` to the same collection;
  both holes are closed).
- After the fix: `make test` prints
  `All 868 engine test suites passed successfully!` — 868 of 868, the pin
  and the former canary suite 851 among them.
- In the sanitizer build:
  `make -j2 asan-suite SUITE=tests/suites/897-a-collection-inside-a-transfer-walk-keeps-the-list.cpp`
  runs the suite alone and passes it (a use-after-free of the walk's locals
  or of `port2` is what ASAN would have caught).

A whole run of `make test` is the command anyone can run; the number it
prints is 868 suites, all passing.

## What is still open

Nothing of row 34: the row's file records the fix and the corrected repro
(`js.load_page(html)` — the row's literal `js.eval(html)` never loads a
document). The rule the phase leaves behind is written into the finding: a
native walk that runs script beside its own locals roots them with
`WalkRoots`. Suite 851 stops being a canary — it is an ordinary suite again,
and the pin carries the trip.
