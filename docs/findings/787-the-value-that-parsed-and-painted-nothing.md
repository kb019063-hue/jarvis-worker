# Finding 787 — the value that parsed and painted nothing

Status: **resolved** by Phase 787
(`docs/phases/787-a-repeating-linear-gradient-background-repeats-its-stops.md`):
`repeating-linear-gradient()` backgrounds paint. No engine defect beyond the
missing paint was found; what the phase found is the *shape* of the gap, and
one suspicion about the sampler that was checked rather than assumed.

## The finding

The longhand did not refuse the repeating form — it *accepted* it:
`has_background_image` was set, the gradient and the URL both cleared, and
the box painted nothing, silently. The shorthand's expander kept the token
whole and passed it through, so the value survived parse, resolve and layout
and vanished only at paint: no error anywhere, and a page asking for stripe
backgrounds got its parent's background colour instead. "Recognised, accepted
as a background-image, and not yet painted" is the quietest failure mode a
painter can have — there is nothing to catch, because every layer before the
last believed the value worked. The row had named the missing paint; what it
had not named was that the gap was one deliberate branch away from painted,
on a parser that already contained the whole grammar.

The suspicion checked: baking the repetition into the stop list produces
same-position stop pairs at every tile boundary, and the sampler's rule for
them (`span <= 0` takes the later stop's colour) is exactly the hard edge a
tile boundary wants — read in `sample_linear_gradient` before relying on it,
not assumed.

## The rule it breaks

None of the language's. The repo-level lesson is the same one findings 752,
764 and 779 keep finding from different angles: a feature's absence that is
wired to look like success — accepted, resolved, hashed, hashed equal to
itself — is invisible to every check that trusts the layers below the
painter, and only a pixel assertion at the last layer can see it.

## The fix

Phase 787, section 2: both prefixes parse through the one grammar, and the
repetition is baked into the stop list at resolve time — the §3.4.3 fixup,
then tiles at the period last-minus-first, a zero period the last stop's
colour as two solid stops — leaving the painter, the paint command and the
style hash untouched. The "not yet painted" branch keeps only
`radial-gradient(` and `conic-gradient(`.

## Verified

`make -j2 suite
SUITE=tests/suites/787-a-repeating-linear-gradient-background-repeats-its-stops.cpp`
prints `1 suite(s) passed`: forty pinned pixels of a tiled row repeating
every ten, the plain gradient's clamp past the first period as the
difference the repetition makes, the degenerate solid, the vertical repeat,
the uneven three-stop tile and the shorthand path, all cross-checked against
an independent walk of the same arithmetic. On the tree before the change it
fails at the first repeating pixel.

## What it still costs

`radial-gradient(` and `conic-gradient(` sit in the same silent branch —
accepted, resolved, unpainted — until their own phases; the finding's shape
applies to them unchanged, and a pixel assertion at the paint layer is what
will see them land.
