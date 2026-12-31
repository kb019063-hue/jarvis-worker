# A layered `background`'s computed position is out of order where a layer names no position, and a one-layer `background` does not read back the list a later longhand gave it

**A loss of #1000's own, written down** (`docs/rules/landing.md`, "A
loss of its own, written down"; Grebe's pull request, landed at
`253661e` in the watch of 16 December 2026, #1155).

```js
var d = document.createElement('div'); document.body.appendChild(d);

// 1. The computed position of layers that do not all name one
d.style.setProperty('background', 'none, none right bottom');
getComputedStyle(d).backgroundPosition;  // Chromium 158: "0% 0%, 100% 100%"
                                         // here since #1000: "100% 100%, 100% 100%"
d.style.setProperty('background-image', 'none');
getComputedStyle(d).backgroundPosition;  // Chromium 158, and main before #1000: "0% 0%"
                                         // here since #1000: "100% 100%"

// 2. A background of one layer, then a longhand with a list
d.removeAttribute('style');
d.style.setProperty('background', 'red');
d.style.setProperty('background-position', 'left top, right bottom');
d.style.cssText;     // Chromium 158, and main before #1000: "background: left top, right bottom red;"
                     // here since #1000: "background-image: none; background-position: left top,
                     //   right bottom; background-size: auto; background-repeat: repeat; ..."
d.style.background;  // Chromium 158, and main before #1000: "left top, right bottom red"
                     // here since #1000: ""
```

Before #1000 `main` kept one layer of a `background` and answered these
with that layer or with the text as written, which is the browser's
answer here and wrong on 11,348 other lines of the same page. #1000
keeps every layer as longhand lists. The two shapes above are what that
store answers wrongly; Grebe gives the reason in #1000 (7758981458): both are
on the side of the store, and no mend was found there that does not
move the loss elsewhere.

**1. The position list (12 lines).** After a `background` of several
layers whose first layer names no position and a later one does, and
then `background-image` set to `none` or removed, the computed
`background-position` is one entry, the first layer's `0% 0%`. Here it
is the later layer's:

| the `background` | then | Chromium 158, `main` before | since #1000 |
| :--- | :--- | :--- | :--- |
| `none, none right bottom` | `background-image: none` through the attribute and by `setProperty`; removed | `0% 0%` | `100% 100%` |
| `none, none center, none blue` | the same three | `0% 0%` | `50% 50%` |
| `none, none center / cover` | the same three | `0% 0%` | `50% 50%` |
| `none, linear-gradient(red, blue) right` | the same three | `0% 0%` | `50% 100%` |

The list is out of order before the image is cut, where `main` was
wrong too and nothing counted as lost. A layer that names no position
does not hold `0% 0%` in its place, and one keyword alone is read on
the wrong axis (the page `bp`, in Lander's note of 16 December in #1000
that says it holds):

| the `background` | Chromium 158 | since #1000, through the attribute | by `setProperty` |
| :--- | :--- | :--- | :--- |
| `none, none right bottom` | `0% 0%, 100% 100%` | `100% 100%` | `100% 100%, 100% 100%` |
| `none 10px 20px, none, none` | `10px 20px, 0% 0%, 0% 0%` | `0% 0%, 0% 0%, 10px 20px` | the same |
| `none 1px 2px, none, none 5px 6px` | `1px 2px, 0% 0%, 5px 6px` | `0% 0%, 5px 6px, 1px 2px` | the same |
| `none left, none right` | `0% 50%, 100% 50%` | `50% 0%, 50% 100%` | the same |
| `none center, none left, none red` | `50% 50%, 0% 50%, 0% 0%` | `0% 0%, 50% 0%, 50% 50%` | the same |

Where every layer names a position the list is right
(`none 1px 2px, none 3px 4px, none 5px 6px`), and `background-repeat`
is right in all of these. Whoever takes this row mends the list, and
the 12 lines follow from it.

**2. The shorthand after a longhand list (8 lines).** `background: red`
and then `background-position: left top, right bottom`, or
`background-repeat: no-repeat, repeat-x`, through the attribute and by
`setProperty`: the browser writes `background: left top, right bottom
red;` and `background: no-repeat, repeat-x red;` and reads `background`
back as that text. Here the `cssText` spells out the longhands and
`background` reads empty.

The counts, at `253661e` on `main` `97d3ec4`, Chromium 158: over the
three pages of the trial (`bg`, the neighbour page, `bx`) 22,054 lines,
6,522 mended, 20 lost, all 20 on the neighbour page (16,493 lines:
11,348 wrong on `main`, 6,134 with it). The generators of the two large
pages are in Junco's notes in #1000 (7665958971, 7667055667), `bx` is
in Lander's note 7760632374 in #1059.

**Resolved in Phase 1556**
([phase](../phases/1556-a-background-position-keeps-its-four-values.md),
[finding](../findings/1556-the-position-grammar-was-two-words-wide.md)):
both pieces of this row verify against Chromium 158 line for line on the
main that pull request branched from — the row-172 mends landed after this
file's tables were taken at `253661e`, and the suite pins them. The
verification probe found the row's neighbouring ground still open and mended
it in the same pull request: the three- and four-word edge-offset forms of
`background-position` are now kept whole in the store (the shorthand layer
store cut the tail), resolved to the two components the browser answers
(`right 10%` is `90%`, a far length is `calc(100% - <length>)`, a
near-edge calc is evaluated), the single `background-position-x`/`-y`
compute their own offsets and compose the pair, and a `background` the
grammar refuses — a colour above the bottom layer, a second colour —
declares no longhand, where the six list-valued computed reads answered
`''` and the cascade table took the last colour word it could find
(`background: red blue` coloured blue).
