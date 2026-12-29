# Phase 1639: SVG `stroke-dasharray` follows the document cascade

This is the remaining `stroke-dasharray` part of
[task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md).
It fails [finding 1639](../findings/1639-svg-stroke-dasharray-did-not-follow-the-document-cascade.md).

## What was wrong

The SVG painter still read `stroke-dasharray` from presentation attributes and
the inline `style` attribute. A stylesheet rule therefore could not replace an
attribute's dash pattern, and the property did not participate in the same
inheritance, `all:`, variable and layer-rollback paths as the other SVG paint
properties. The script-facing computed-style reader did not expose the
presentation hint either.

The old scalar list handling also could not preserve the property's list
grammar. Commas and whitespace are both separators, comments are token
separators, and each number, length or percentage is a separate component.
A negative literal makes the list invalid, but a negative term inside a valid
math function is not a negative top-level literal: the calculation has a
non-negative range and its evaluated result is clamped to that range.

## What changed

- `src/render/SvgRenderer.cpp` adds a comment-aware dash-list splitter and
  grammar shared by presentation hints and the document cascade. Components
  resolve as numbers, absolute lengths, percentages and math expressions;
  percentages use the current root SVG viewport's normalized diagonal. The
  cascade keeps a computed list for CSSOM and a second, fully resolved used
  list for the canvas, so inheritance does not mix the two forms.
- The property joins the existing probe and per-layer bucket machinery. It
  therefore has the same presentation-hint precedence, inline and important
  ordering, variables, CSS-wide values, `all:` expansion and `revert-layer`
  behavior as the earlier SVG paint phases. Odd lists retain the canvas's
  repetition behavior, and an all-zero list paints solid.
- `src/js/DomStyleBindings.cpp` adds the property to the SVG presentation
  hints and computes the same canonical list for script. Negative top-level
  literals are rejected. Valid calculations are accepted with negative terms;
  pure length, percentage and number results clamp to zero, while a mixed
  length/percentage calculation remains symbolic in computed style and its
  used value clamps to zero for painting. Invalid-at-computed-value-time
  values fall back to the inherited value or the initial `none`, as appropriate.
- `tests/suites/1639-svg-stroke-dasharray-follows-the-cascade.cpp` covers
  pixels and computed style for hints, stylesheet and inline precedence,
  importance, inheritance, malformed and negative lists, comma/whitespace and
  comment parsing, variables, percentages, odd lists, `all:`, layer rollback,
  and negative pure and mixed calculations.

## Evidence

- `make -j2 suite SUITE=tests/suites/1639-svg-stroke-dasharray-follows-the-cascade.cpp`
  — **1 suite passed, each alone**.
- The related suites 1366, 1428, 1431, 1471, 1521 and 1595 each passed when
  run separately with their own suite files.
- `make -j2 all` — **Build complete: build/litebird**.
- `make js-conformance && make dom-conformance` — **JavaScript 1202/1203** with
  zero crashes or timeouts, and **DOM 678/678** with zero crashes or timeouts.
- `python3 tools/ci/check_suites.py` — the new suite has the required one-file,
  one-`TEST` shape; the check passed.
- `git diff --check` — passed.

The aggregate `make -j2 test` was attempted, but did not complete in this
sandbox: it stopped in unrelated WebSocket suites. Sequential shards 0/3 and
1/3 each passed **464 of 1392** engine suites; shard 2 stopped at
`websocket_handshake_security_and_secure_transport` with `std::system_error`,
and that suite passed when run alone. The earlier full-run WebSocket failures
also passed alone. No aggregate full-suite pass is claimed here.

No reference browser was available for a separate Chromium differential run;
the committed pixel and computed-style suite is the regression evidence.

## Still open

Percentage stroke lengths under a nested `<svg>` still use the root viewport's
diagonal. Resolving them against the nested viewport's own basis is a separate
clause and is not changed by this phase.
