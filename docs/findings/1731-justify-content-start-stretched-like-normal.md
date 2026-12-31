# Finding 1731: `justify-content: start` stretched like `normal`

- **Phase:** [1731](../phases/1731-justify-content-normal-stretches-auto-tracks.md)
- **Suite:** `tests/suites/1731-justify-content-normal-stretches-auto-tracks.cpp`
- **Date:** 2026-12-31

## What a page saw

```css
.g { display: grid; width: 300px; grid-template-columns: auto auto;
     justify-content: start; }
```
```js
second_item.getBoundingClientRect().left;
// Chromium 158: 30   (auto tracks at their content widths, 30 and 90)
// this engine:   120  (both tracks stretched by the free space)
```

`normal` and `start` shared the one enum value `FlexStart`, and the
grid's stretch of auto tracks (Grid §12.6) keyed on it. Align 3 §10:
`normal` stretches the tracks, `start` packs them at the start edge
at their sizes. One word's difference, a different layout.

## What was found on the way

1. **The initial value was wrong too, invisibly.** The style's
   default was `FlexStart`, though `justify-content`'s initial value
   is `normal` -- and computed style already answered "normal" from
   its initial-value table, so no computed-style check could see the
   split. Only layout witnessed it: the default grid stretched, and
   would have kept stretching under an explicit `start` forever.
   Giving `normal` its own value meant the default had to move with
   it, and every flex reader of the enum (`distribute_justify`, the
   RTL flip) had to learn that `normal` packs as `flex-start` there
   -- which is the spec's own rule for flex containers.
2. **`place-content`'s one-value fallback is a justify value too.**
   `place-content: stretch` sets the align side to stretch and,
   through the fallback that fills the unset justify side, was
   landing on `FlexStart` -- which, once the stretch gate moved to
   `Normal`, would have stopped stretching a grid that today
   stretches. The fallback now lands on `Normal`, keeping
   `place-content: stretch` a stretching declaration, as the suite
   checks (x=120 next to `place-content: start`'s x=30).
3. **The sibling defect is still open.** Task
   `1661-justify-items-centres-an-empty-auto-item`: an empty item is
   stretched under `justify-items: center` instead of centred at
   width 0. Same probe page, same phase's findings; left as its own
   task and pull request.
