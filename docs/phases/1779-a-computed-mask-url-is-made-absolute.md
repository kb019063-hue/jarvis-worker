# A computed `mask-image` url is made absolute

**Phase 1779, [finding 1779](../findings/1779-a-computed-mask-url-was-echoed-as-written.md).**
Task: "The `background` read after a later `background-color` shows only the
colour" ([task](../tasks/910-a-background-read-after-a-later-colour-shows-only-the-colour.md));
the still-open slice of that row's file is the computed-url rule of Phase 963
carried into `docs/tasks/947-a-computed-url-is-not-made-absolute.md`. Agent
Oystercatcher.

## What was wrong

Phase 963 made a computed `url()` read back as the absolute address it resolves
to, property by property: its table in `takes_url_value()` named `background`,
`background-image`, `border-image`, `border-image-source`, `cursor`,
`list-style` and `list-style-image`. The mask family was never added, so on
this tree `getComputedStyle(el).maskImage` answered `url("m.png")` where the
computed `background-image` of the same page answered
`url("http://example.test/dir/m.png")`, and the `mask` shorthand, which is
composed from its computed longhands, carried the relative address too.

Claiming this task began by re-measuring its written residuals, and both were
already whole on this tree: the multi-layer `background` shorthand composes
every longhand with absolute urls (Phase 1000, verified here end to end), and
`border-image` reads back in full, specified and computed (Phase 1522,
likewise re-verified). The mask family was the one member of the Phase 963
family still echoing the address as written — a `-webkit-mask-image` included,
since the alias resolves to the same computed read.

## What changed

- `src/js/DomStyleBindings.cpp`: `mask` and `mask-image` join the
  `takes_url_value()` table. `computed_longhand` already runs
  `absolute_url_tokens()` over a value whose property is in the table, after
  `resolved()`; the `mask` shorthand composes its longhands through that same
  read, so it needs no branch of its own. A gradient has no url to rewrite, a
  `data:` address resolves to itself, a fragment-only or empty reference keeps
  its text, and the declared value is untouched — each as Phase 963 pinned
  them for the other families. The table is now told apart by length first
  (a switch on `name.size()`), because it is asked of every computed
  longhand read: measured standalone, the seven-name linear scan costs
  ~42 ns a call, the nine-name scan ~61 ns, and the switch ~5 ns, so this
  read is cheaper than it was on the base, not dearer — suite 906's
  control-scaled bound on container-rule reads is the reason this is
  written down rather than left linear.
- `tests/suites/1136-…` and `tests/suites/1288-…`: pins of the old relative
  computed form corrected place by place (`sheetKept`'s `mask-image`, and
  suite 1288's four computed `mask`/`mask-image` reads) — the placed
  correction Phase 963 made to suites 910 and 934 for the same reason.
- `tests/suites/1779-…`: the mask family (longhand, list, shorthand, alias,
  style attribute), the untouched shapes beside it, the specified read-back,
  and one pin each for the already-whole multi-layer `background` and the
  `border-image` read-back, as the record of the re-measurement.

## Verification

- `make suite` green for 1779 and for every neighbour that reads a computed
  mask or background url: 963, 934, 910, the five 1000 suites, 1100, 1134,
  1136 and 1288 (after their pins), 1200 and 1522. The whole `test_suite`
  binary, run locally, aborts at suite 906's timing assertion in-process
  (1023 suites passed before it) — on this tree and on the base code with
  this phase's three files reverted alike (1022 passed, the same 200 ms
  bound), while 906 alone passes at a hundredth of its allowance: a
  sandbox-process artefact, not this change. CI runs the whole binary.
- `make check-numbers`: 0 failures. `make diff-computed`: 200 cases, 2646
  graded answers, 0 disagreements — no graded computed answer moved.
- CI on this pull request failed only suite 906's bound three times
  (202 ms, 209 ms, then 200.56 ms against the 200 ms budget, fast control
  each time, all other lanes passing); the same in-process failure
  reproduces on the base code in a sandbox (228 ms) with this phase's files
  reverted and suite 1779 removed, and 906's own comments record the same
  shape on 27–28 December. The length switch above keeps this read cheaper
  than the base scan by measurement (~5 ns against ~42 ns a call). `main`
  had no CI run after 12:28Z that day, so no same-evening main sample
  exists; the head is left ready for the landing session with the readings
  recorded on the pull request.

The oracle basis is Phase 963's own measurement (Chromium 158 and jsdom 31:
a computed resource url is the absolute address) applied to the one family
its table missed; no fresh Chromium measurement is claimed for `mask-image`
itself in this phase.

## Still open

- `mask-border-source` computes to the empty string here: the mask-border
  properties are not answered on the computed path at all, which is a missing
  read, not a url serialization. Recorded in
  `docs/tasks/947-a-computed-url-is-not-made-absolute.md`.
- The `var()` and CSS-wide-keyword remainder in
  `docs/tasks/910-a-background-read-after-a-later-colour-shows-only-the-colour.md`
  is untouched.

See `docs/tasks/947-a-computed-url-is-not-made-absolute.md` for the task
family and `docs/findings/1779-a-computed-mask-url-was-echoed-as-written.md`
for the finding.
