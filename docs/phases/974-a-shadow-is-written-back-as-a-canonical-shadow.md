# A shadow is written back as a canonical shadow

**A shadow is written back as a canonical shadow.** The row
`docs/tasks/962-a-shadows-value-keeps-its-written-text.md` stood open since Phase 962: a
valid `box-shadow` was checked but its text echoed as written, where both references write a
canonical shadow of their own. `setProperty('box-shadow', '0 0 2px red')` read back
`0 0 2px red`; both jsdom 31.0.0 and Chromium 158.0 write `red 0px 0px 2px`.

The review of the row measured seventy shapes in both references, eighteen of them at every
write path (`setProperty`, `cssText`, the `style` attribute, the camel accessor), and the two
agree on every graded field
([finding](../findings/974-what-a-canonical-shadow-writes.md)): per comma
layer, the colour first in the form a colour is written back as, the lengths in x, y, blur,
spread order in their own canonical text, `inset` last; no colour is invented where the layer
has none; layers join with a comma and one space.

## What was wrong

The normaliser of Phase 962 split a shadow's layers at every comma — including the commas
inside `rgb(…)` and friends — so a functional colour broke the layer parse and the whole
value was refused (`box-shadow: 0 0 2px rgb(255,0,0)` wrote nothing at all), and it stored a
valid shadow exactly as written. The measurement also found the colour forms of a shadow were
narrower than the engine's colour parser: `rgba(...)`, `hsl(...)`, spaced `rgb(…)` and
8-digit hex were refused where both references take them.

## What it does now

The layers split at the commas that are not inside a function's parentheses. Each layer is
parsed against the grammar both references hold (two to four lengths, one colour, one
`inset`, no percentage, no negative blur — Phase 962's checks, unchanged) and written back in
the canonical form: the colour first through the colour serialiser a `color` declaration
already uses, each length through the length serialiser (`0` is `0px`, `-0px` is `0px`, a
`calc()` folds and sorts what folds and keeps its text where it cannot), `inset` last. A
value that carries a `var()` anywhere is kept as written, as before.

The paint path reads the stored text and already takes a shadow in any token order — the
canonical order is one of the written orders — so the render and pixel suites see no change.

Measured and pinned in `tests/suites/974-a-shadow-is-written-back-as-a-canonical-shadow.cpp`
(one suite, one test). The three things the two references disagree on — a zero third length,
`currentcolor`, and the computed value's longhands — are not graded and are named in the
suite.

## Files

`src/js/DomStyleBindings.cpp` (the box-shadow normaliser), `tests/suites/974-*.cpp`,
the ledgers `tests/computed/`

## Described in

CSS Backgrounds 3 §7.2 (`<shadow>`), CSSOM §6.6.1 (the value is stored as it parses and
serialised as the component values serialise),
`docs/tasks/962-a-shadows-value-keeps-its-written-text.md`,
[the finding](../findings/974-what-a-canonical-shadow-writes.md)

## Note

`setProperty('box-shadow', '0 0 2px red')` and the four shapes of the row's note are the
smallest probe: both references answer `red 0px 0px 2px` and the shapes' canonical forms for
every one. `make diff-style-api` and `make diff-declarations` are the differentials that
count the rest.
