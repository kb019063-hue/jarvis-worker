# A `clip-path` declaration loses its function name after earlier `clip-path` declarations in one process

**Still open:** the declaration that arrives at the painter without its
`circle(`. Found by Phase 1684 while measuring `clip-path: circle()`:
in one process, after a run of earlier renders whose inline styles declared
`clip-path: circle(...)` in other forms (`circle(0)`, `circle(12px at
50% 50%)`, `circle()`, `circle(50% at 50% 50%)`, `circle(farthest-side at
50% 50%)`, `circle(6px at 0% 0%)`), a later render declaring
`clip-path: closest-side at 25% 50%)` — the full value
`circle(closest-side at 25% 50%)` — reached `PaintCommand` with its computed
`clip_path_str` already truncated to `closest-side at 25% 50%)`: the stored
value is the authored one with the first seven bytes, `circle(`, gone. The
box then painted whole, as if no `clip-path` had been declared. The same
sequence in a fresh process, or alone, stores the value whole and paints the
disc; the truncation is not deterministic across builds — it appeared in
the unit-suite binary and in one probe binary, and not in later runs of a
second probe binary over the identical sequence — which points at a cache
or view whose lifetime or key depends on allocation, not at the value
grammar. Phase 1684's suite therefore asserts the off-centre position with
`circle(10px at 25% 50%)` and records this task rather than the spelling
that exposes it; the painter reads whatever string it is handed and is not
where the bytes went missing (the truncated string is already the computed
style's when the display list is built).

**Still open:** find where a declaration value is handed back as a suffix
of itself — a stored view into a temporary, or a cache entry keyed by the
shape's arguments and read as the whole value — in the inline-style /
declaration path, and hold the sequence above to the whole value in a
suite. An ASan run of that sequence is the likeliest way to catch it, the
unit suites being the one build that runs here.

## Files

`src/css/CssParser.cpp`, `src/css/StyleResolver.cpp`,
`src/css/DocumentStyles.cpp` (not yet localized: the symptom is observed in
the computed `clip_path_str`, downstream of all three)

## Described in

[finding 1684](../findings/1684-a-clip-path-value-arrived-without-its-function.md),
[phase 1684](../phases/1684-clip-path-circle-and-ellipse-paint.md)

## Note

Measured 29 December 2026 on `main` at `725100b8d` with the painter's own
debug print (since removed): nine renders in one process in the order
above; the ninth render's computed `clip_path_str` was
`closest-side at 25% 50%)` (31 bytes) for the authored
`circle(closest-side at 25% 50%)` (38 bytes). In a fresh process the same
declaration stored whole and painted its disc pixel-exactly (centre
`(110,112)` red, `(139,112)` and `(100,100)` the page colour, on the red
40x24 box at `(100,100)` that Phase 1500's suite uses).
