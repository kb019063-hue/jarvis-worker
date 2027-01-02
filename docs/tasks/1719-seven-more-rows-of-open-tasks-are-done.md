# Seven more rows of "Open tasks" are done, and the table still says open

Found on 10 December 2026, checking the open rows against Chromium 158 on
`6a524dd`: seven rows have nothing left in what they name, each probed with
the same script in the engine (`build/litebird --run-script`) and in Chromium
(`tools/watch/chrome.sh`), answers compared. The rule that lets this pull
request strike them is `AGENTS.md` point 4, enforced by `struck_only` in
`tools/ci/check_pr.py`: a document-only pull request may strike a row whose
work is in the tree when the strike is the only change to the row and every
phase named has a write-up.

**Done in #1719** (no phase, no finding: a document-only pull request): the
seven rows struck in `AGENTS.md` with phase links only, and this file's own
row struck with them.

| row | done in | evidence (engine, Chromium 158) |
| :--- | :--- | :--- |
| `AggregateError` exists | Phase 285 | `function`, `function` |
| `Path2D` exists | Phase 426 | `function`, `function` |
| A `JSON.parse` reviver is told the text it read | Phase 405 | `"1"`, `"1"` |
| Canvas `filter` exists | Phase 406 | `true`, `true` |
| `::before` and `::after` generate | Phase 215 | `"Z"`, `"Z"` |
| An attribute selector keeps its source quotes | Phase 891 | `[data-x="1"] { color: red; }`, same |
| `<dialog>` gets its UA box and centring | Phase 223 | `block` and `78x57`, same |

Not struck, because only part of each row was checked: `TextDecoder` (the
streaming half), `matchMedia` and a sheet's `media` (the sheet half), canvas
shadows (the off-canvas pixels), `WebAssembly` (SIMD), and the group rule,
whose row still says nothing is fixed although its phases say otherwise. The
`calc()` echo row is not struck either: its phase is on `main`, but the probe
did not separate the canonical form from the written one.

Still open, found on the same page (not in these rows' text): the engine's
`getComputedStyle` answers the element's colour for `::first-line` (red,
where Chromium gives blue), the canvas context carries 32 own properties
where Chromium carries none, `getBoundingClientRect` ignores `transform:
scale` (50, where Chromium gives 100), and an inline-flex line is 60 px high
where Chromium gives 64.
