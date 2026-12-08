# Computed `background` serialization remains partial

Phase 934 fixes the color-only read for a supported single-layer `background`
containing a URL or none image and a numeric two-part position: it composes the
winning computed longhands in Chromium's order. A later `background-color` no
longer discards the URL and other components in that slice. Chromium and jsdom
do not agree on the exact shorthand string; the reference probe and the limit of
this choice are in `docs/phases/934-computed-background-after-a-color-override.md`.

Still to do: serialize multiple layers, gradients, keyword positions, declarations
made only of longhands, and the all-default/color-only case. An unsupported
multi-layer declaration still returns its old stored text after a later color
change, and its component longhands are not all answered. CSS-wide shorthand
inheritance and `var()` need general treatment too. These cannot be fixed by
blindly composing the current longhands because the existing shorthand expansion
cannot interpret every value or produce every normalized component.

Originally identified in Phase 910: `docs/phases/910-a-shorthand-read-back-answers-for-its-longhands.md`, section 4.
