# Finding 1310 — zoom's layout half: a box under `zoom: 2` keeps its own size, and a border or an outline paints in whole pixels

**Status: fixed** for the row's question: a box under `zoom: 2` is laid out
twice its declared size, its computed `width` and every used-value reader
answer its own units, and a border or an outline floors to the whole pixel
it paints in. What is left is what the phase found and did not do: the
`min-width` computed value reading `auto` against Chromium's `0px` (no zoom
involved), `scrollWidth` not counting content that overflows the padding
box, the number parser refusing a leading-dot `.5`, the painter's stroke
taking the unfloored outline width, and the task's other two items — a
`zoom` of a length divided by a length, and the initial-value-list
properties with no grammar entry — which are rows of their own.

**Severity:** on the row's page (`font: 16px/20px monospace`, an 800px
body), a box declared 100 by 40 under `zoom: 2` was laid out at 100 by 40
here against Chromium's 200 by 80: `getBoundingClientRect` answered
`100.00x20.00` against `200.00x40.00`, the computed `width` read `800px`
against `400px`, and the body that held it was `59.00` tall against
`98.00`. Every used-value reader followed the layout: `offsetWidth` read
`200` against Chromium's `100` — painted pixels handed back as the
element's own — `offsetTop` and `offsetLeft` did the same, and `clientWidth`
and `clientHeight` with them. A border or an outline was wrong without any
zoom at all: `border: 1.5px` laid a `100px` content box out at `103.00`
against Chromium's `102.00` (CSS UI 4 §3.2 floors a drawn width to a whole
pixel, `1.5px` being `1px`), `border-width: 3px` under `zoom: 0.5` laid out
1.5 and read `3px` where Chromium lays out 1 and reads `2px`, `outline:
5px` under `zoom: 1.5` read `5px` against `4.66667px`, and a generated box
inside a `zoom: 2` parent was sized in the parent's pixels and read `74px`
against `80px` while its parent's undrawn border read `3px` against
`0px`.

**Found by:** the landing session's task row, measured on 21 December 2026
on this pull request's head and on `main`; the row was open on `main`
(`2b9a8ac`) when this pull request claimed it. This is that pull request.
