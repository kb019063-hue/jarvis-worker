# Finding 1552 — the position was the author's words

## What was asked

Nothing had asked it. The row this phase writes is new: `object-position` was
read back as the text that was written, and no test, task or phase had compared
it with a browser. It was found by asking `getComputedStyle` about a property the
engine paints correctly and reading the answer.

## What the oracle said

Chromium 158.0.0, 28 December 2026, through `tools/watch/chrome.sh`: write
`object-position` on a `div`, then read `el.style.getPropertyValue(...)` and
`getComputedStyle(el).objectPosition`:

    center                 ->  `center center`   and  `50% 50%`
    top                    ->  `center top`      and  `50% 0%`
    top left               ->  `left top`        and  `0% 0%`
    left 50%               ->  `left 50%`        and  `0% 50%`
    right 10px bottom 20px ->  as written         and  `calc(100% - 10px) calc(100% - 20px)`
    right 0 bottom 0       ->  `right 0px bottom 0px` and `100% 100%`
    0 0                    ->  `0px 0px`         and  `0px 0px`
    left 10px top          ->  nothing           and  `50% 50%`

The engine answered `center`, `top`, `top left`, `left 50%`, the two-edge form as
written, `0 0`, and stored `left 10px top` as a declaration.

## What the oracle found

That a `<position>` has **two forms and one grammar** and the engine had none of
the three:

- the *declaration* is the pair with the missing axis filled by `center` and the
  horizontal keyword first — `top left` is `left top`, `center right` is
  `right center` — and every component written the way a length is written
  anywhere in this engine (`0` is `0px`);
- the *computed* value is two offsets: a keyword is a percentage, and the second
  half of a two-edge pair is measured from the far edge, which Chromium writes as
  `calc(100% - <length>)`, folds to `100%` for a zero and to `100% - p` for a
  percentage (`right 50%` is `50%`);
- the *grammar* refuses what names one axis twice or leaves one unnamed after a
  vertical keyword: `top 10px`, `left left`, `left 10px top`, `10px 20px 30px`.

## Why it happened

`object-position` is painted from `object_position_x`/`object_position_y`, so the
cascade parsed it and the painter used it; but the declarations store keeps the
text and answers it for any property with no serialising branch, and the computed
door does the same. Nothing in the engine was wrong about *where the image goes*
— only about what the page is told. `background-position` has had both branches
since Phase 1000; `object-position` shares the grammar and had neither.

## What it cost

One function, `object_position_text`, called from two places:
`normalize_value` (the stored form, and the refusals) and `computed_value` (the
computed form, and the initial pair for a value the grammar refuses). The paint
path, the cascade's own parse and every other property are untouched. The
`background-position` two-edge fold is the same arithmetic and is *not* fixed
here: it is a separate defect, measured at the same time and named in
`docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`.
