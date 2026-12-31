# The user-agent body colour is the initial black

**Phase 1481** closes the row the Phase 1388 probes named beside theirs: the
resolver's user-agent sheet (`src/css/StyleResolver.cpp`) carried an
invented `body { color: #222222; }` — Chromium's user-agent sheet sets no
colour at all, so the browser's body text and every `currentcolor` edge
answer the initial black (CSS 2.1 §14.1). The object model's own sheet has
no such rule, so `getComputedStyle` answered `rgb(0, 0, 0)`: one engine,
two cascades, two colours, and the painted one was the wrong one.
`tests/suites/1275-a-query-container-is-found-however-its-rule-names-it.cpp`
had pinned the divergence as known ("paints `#222222` / reads `rgb(0, 0,
0)` … each reader keeps its own").

Measured on 28 December 2026 against Chromium 158.0.0 (`build/reference`)
on the two-element probe page — `border-width: 7px; border-style: solid`
(no colour: the ring is `currentcolor`) and one line of unstyled text: the
engine painted the ring `(34, 34, 34)` where the browser painted `(0, 0,
0)`, the text ink differing with it, **1,920 differing pixels of 480,000**;
`getComputedStyle` answered `rgb(0, 0, 0)` in both engines on `color` and
`border-top-color` of both elements, before and after.

## The fix

One rule, removed: the body colour line of the resolver's sheet. The
`dialog` rule's `#222222` stays — that one the standard's own sheet
carries, and Phase 512's inset tones read beside it. After the removal the
ring band is the browser's black and the only pixels that still differ on
the probe page are the glyph anti-aliasing of the text — **422 pixels,
every one inside the text band, none on the ring** — a rasterization matter
of its own, named here and not taken.

## What held the floor, and what holds the black

Four suites had pinned the floor as the colour a rule that does not apply
leaves on the text: 1275 (the two-reader accommodation, now one answer),
845, 876 and 906 (the container-query floors). Each expectation is mended
to the browser's answer, `rgb(0, 0, 0)` — the colour the mended suites
grade against Chromium 158.0.0, painted and read alike. The row's own
suite, `tests/suites/1481-the-user-agent-body-colour-is-the-initial-black.cpp`,
pins the law on the probe page's geometry: the four ring bands black, the
body's computed `color` and a `currentcolor` edge the initial black, the
object model's answer beside them.

The WPT-pair ledger pays five debts the removal settled the same day:
`t422-rgba-a0.0-a`, `t422-rgba-a1.0-a`, `t422-rgba-clamping-a0.0-b`,
`t422-rgba-clamping-a1.0-b` and `t423-transparent-1-a` of `css-color` —
the rgba alpha pages whose text painted the sheet's floor where the
browser paints the initial black. Deleted from
`tests/wpt-reftests/ledger.txt`, and `make reftests` exits clean.

## Gates

`make -j2 test` passes **1,272/1,272** engine suites and **114/114**
cross-origin checks; `make render-conformance` matches **95/95** reftest
pages and **41/41** body-origin pages; `make reference-diff` matches
**36/36** pages, 0 boxes disagreeing; `python3 tools/ci/check_suites.py`,
`tools/ci/check_docs.py --base origin/main`, `make check-numbers` and
`git diff --check` are clean.

## Files

`src/css/StyleResolver.cpp` — the removed line;
`tests/suites/1275-a-query-container-is-found-however-its-rule-names-it.cpp`,
`tests/suites/845-container-queries-evaluate-inline-size.cpp`,
`tests/suites/876-a-not-or-a-name-in-a-container-query-is-read.cpp`,
`tests/suites/906-getcomputedstyle-with-many-container-rules.cpp` — the
floors mended to the browser's;
`tests/suites/1481-the-user-agent-body-colour-is-the-initial-black.cpp` —
new.

## Described in

[task 1481](../tasks/1481-the-user-agent-body-colour-paints-where-the-browser-and-the-object-model-answer-black.md)
(the row of AGENTS.md's table),
[finding 1481](../findings/1481-the-body-colour-the-two-cascades-disagreed-on.md),
[phase 1388](1388-a-lone-css-wide-keyword-answers-the-cascade.md) ("Named
beside it, left as rows"), CSS 2.1 §14.1, HTML §Rendering 15.3.1.
