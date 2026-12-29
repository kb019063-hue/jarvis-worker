# `object-position` reads back the text that was written instead of a position

**`object-position` is one `<position>` (CSS Images 3 §4.3) and the engine kept
the author's words**: `el.style.objectPosition = 'center'` read back `center`
where Chromium 158.0.0 reads `center center`, `'25%'` read back `25%` where it
reads `25% center`, the computed value of `center` was `center` where the browser
computes `50% 50%`, `right 10px bottom 20px` computed as itself where the browser
computes `calc(100% - 10px) calc(100% - 20px)`, and `left 10px top` — three words
that are no position at all — was stored as a declaration while Chromium refuses
it.

**Resolved in Phase 1552**
([phase](../phases/1552-object-position-is-read-back-as-a-pair.md),
[finding](../findings/1552-the-position-was-the-authors-words.md)): the
declaration is stored in the pair form Chromium stores (`center` is
`center center`, `top left` is `left top`, `bottom 20px right 10px` is
`right 10px bottom 20px`, `0` is `0px`) and is refused when Chromium refuses it
(three words, a vertical keyword with no horizontal one, a two-edge pair with one
axis missing, two horizontal or two vertical edges). The computed value folds
every keyword to its percentage (`50% 50%`, `0% 50%`, `100% 50%`, `50% 0%`,
`50% 100%`) and every far edge into `100%` (`right 10px` is
`calc(100% - 10px)`, `right 50%` is `50%`, `right 0px` is `100%`). Graded on 35 values, 44 assertions, measured through `tools/watch/chrome.sh` on 28 December 2026, on both
doors (`el.style` and `getComputedStyle`), from a stylesheet, a `style`
attribute, `setProperty` and a `var()`.

**Mended in Phase 1582**
([phase](../phases/1582-object-position-keeps-a-negative-offset.md),
[finding](../findings/1582-the-offset-that-was-not-a-width.md)): the two shapes
that landing left wrong. A component was canonicalised through
`normalize_value("width", …)`, and a width's range is not an offset's, so
`-10px -20%` — a position to Chromium 158 and to `main` — was no declaration
here; it now goes through `normalize_length`, and `right -10px bottom -20px`
computes `calc(100% + 10px) calc(100% + 20px)`. And a far edge was folded by
writing `100% - <offset>` as text, which never reached a `%` inside a `calc()`:
`right calc(10px + 5%) bottom 4px` computed `calc(100% - calc(5% + 10px))` where
Chromium computes `calc(95% - 10px)`; the fold is now a calculation, folded by
`litebird::canonicalize_calc_folded`, so `calc(50% - 10px)` is
`calc(50% + 10px)` and `calc(-10px)` is `calc(100% + 10px)`. Graded on 26 values
through both doors and four more through the other doors, 30 assertions, measured
through `tools/watch/chrome.sh` on 29 December 2026.

**Still open:** the computed value keeps a shape Chromium collapses — a `calc()`
of percentages alone (`calc(5%) 0` computes `5% 0px`), a zero-length term
(`calc(5% + 0px)` computes `5%`), and a font-relative unit (`-2em -3em` computes
`-32px -48px`) — which is a rule of every computed `<length>`, and its own task:
`docs/tasks/1582-the-computed-position-keeps-a-calc-it-could-collapse.md`. The
paint path reads the pair the cascade keeps
(`ParsePosition`'s `BackgroundComponent`s in `StyleResolver.cpp`), so it moved for
neither door and nothing here measures where an `object-fit`ed image lands; a
`var()` whose substitution would be a position is not looked through either — the
computed value stays the initial pair, as it was before the phase. The two-edge
form's *`background-position`* half — the same `calc(100% - 10px)` fold and the
same `0px` — is `docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`
and its own pull request's work, not this row's.

## Files

`src/js/DomStyleBindings.cpp` (`object_position_text`, `position_far`,
`normalize_value`, `computed_value`),
`tests/suites/1552-object-position-is-read-back-as-a-position.cpp`,
`tests/suites/1582-object-position-keeps-a-negative-offset.cpp`

## Described in

[Phase 1552](../phases/1552-object-position-is-read-back-as-a-pair.md),
[finding 1552](../findings/1552-the-position-was-the-authors-words.md); the
`<position>` grammar and its two-edge form: CSS Values 3 §8.1, CSS Backgrounds 3
§2.4; the neighbouring `background-position` work:
`docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`.

## Note

The oracle is a page and two reads: write the value on a `div`, then ask
`el.style.getPropertyValue('object-position')` and
`getComputedStyle(el).objectPosition`. Every answer in the suite is a line of
Chromium 158.0.0's own output; the engine answered the value it was given for
every one of them before the phase.
