# Phase 1552 — `object-position` is read back as a pair

`object-position` is one `<position>` (CSS Images 3 §4.3). `StyleResolver` had
always kept it properly — two `BackgroundComponent`s, `object_position_x` and
`object_position_y`, which the painter uses to place an `object-fit`ed image —
but **what a page reads back was the text the page wrote**. Both doors:
`el.style.getPropertyValue('object-position')` and
`getComputedStyle(el).objectPosition` answered the author's own words, because
neither had a branch for the property and the generic path echoes what the store
holds.

## What the oracle said

Chromium 158.0.0, 28 December 2026, through `tools/watch/chrome.sh`: a `div` in a
page, `object-position` set to each value, then both reads. The engine's answer
was the written text every time:

| written | Chromium's declaration | Chromium's computed value | the engine, both reads |
| :--- | :--- | :--- | :--- |
| `center` | `center center` | `50% 50%` | `center` |
| `left` | `left center` | `0% 50%` | `left` |
| `top` | `center top` | `50% 0%` | `top` |
| `25%` | `25% center` | `25% 50%` | `25%` |
| `0%` | `0% center` | `0% 50%` | `0%` |
| `top left` | `left top` | `0% 0%` | `top left` |
| `center right` | `right center` | `100% 50%` | `center right` |
| `left 10px` | `left 10px` | `0% 10px` | `left 10px` |
| `left 50%` | `left 50%` | `0% 50%` | `left 50%` |
| `center 10px` | `center 10px` | `50% 10px` | `center 10px` |
| `right 10px bottom 20px` | `right 10px bottom 20px` | `calc(100% - 10px) calc(100% - 20px)` | as written |
| `right 50% top 25%` | `right 50% top 25%` | `50% 25%` | as written |
| `right 0 bottom 0` | `right 0px bottom 0px` | `100% 100%` | `right 0 bottom 0` |
| `0 0` | `0px 0px` | `0px 0px` | `0 0` |
| `left 10px top` | *(refused)* | `50% 50%` | stored as written |
| `top 10px` | *(refused)* | `50% 50%` | stored as written |
| `10px 20px 30px` | *(refused)* | `50% 50%` | stored as written |

Three things were wrong, then: the pair a lone keyword leaves half-written, the
computed form (percentage keywords and a far edge folded into `100%`), and the
grammar — three words are no position, and the engine stored them anyway.

## What changed

`src/js/DomStyleBindings.cpp`:

- `object_position_text(text, written, out)` — one `<position>` read as one of
  its two forms. Written: the pair is filled with `center` (`center` is
  `center center`, `top` is `center top`), the horizontal keyword goes first
  (`top left` is `left top`, `center right` is `right center`), the two-edge form
  reads horizontal first (`bottom 20px right 10px` is `right 10px bottom 20px`),
  and every component is written the way a length is written anywhere (`0` is
  `0px`, through `normalize_value("width", …)`). Computed: each keyword is its
  percentage and each far edge is folded (`right 10px` is
  `calc(100% - 10px)`, `right 50%` is `50%`, `right 0px` is `100%`).
- `normalize_value` has the branch that stores that written form, and **refuses**
  what Chromium refuses: three words, a vertical keyword with no horizontal one
  before it (`top 10px`), a two-edge pair that names one axis twice or not at
  all.
- `computed_value` has the branch that answers the computed form, and the
  initial pair `50% 50%` for a value the grammar refuses. A global keyword is
  the cascade's to answer and is left to it.

The paint path is untouched: it reads the pair the cascade keeps, and the pair it
keeps is the same one.

## What is measured, and by what

`tests/suites/1552-object-position-is-read-back-as-a-position.cpp` holds 35
written values through both doors, over 44 assertions: the one-keyword fills, the
horizontal-first pairs, the keyword-and-number orders, the two-edge folds, the
three refused shapes, the same answers from a stylesheet declaration, a `style`
attribute and `setProperty`, and `initial`, `inherit` and a bare `var()` for the
global keywords. Every expected string is Chromium 158.0.0's, read through
`tools/watch/chrome.sh`.

Before the phase the suite fails at its first assertion (`center` reads back
`center`); after it, all 1333 engine suites pass.

## Still open

In `docs/tasks/1552-object-position-is-read-back-as-a-position.md`: nothing on
this property measures where an `object-fit`ed image actually lands, and a
`var()` that would substitute to a position is not looked through. The same
two-edge fold for **`background-position`** — `calc(100% - 10px)`, and `0 0`
reading `0px 0px` — is a defect of its own, measured at the same time and left to
the pull request that owns
`docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`.
