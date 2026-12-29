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

**Still open:** the paint path reads the pair the cascade keeps
(`ParsePosition`'s `BackgroundComponent`s in `StyleResolver.cpp`), so it moved for
neither door and nothing here measures where an `object-fit`ed image lands; a
`var()` whose substitution would be a position is not looked through either — the
computed value stays the initial pair, as it was before the phase. The two-edge
form's *`background-position`* half — the same `calc(100% - 10px)` fold and the
same `0px` — is `docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`
and its own pull request's work, not this row's.

## Files

`src/js/DomStyleBindings.cpp` (`object_position_text`, `normalize_value`,
`computed_value`), `tests/suites/1552-object-position-is-read-back-as-a-position.cpp`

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
