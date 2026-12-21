# An inline element that is a flex item has no rectangle: `getBoundingClientRect` is empty, `offsetWidth` is 0 and the computed `display` is `inline`, for a `span` or an `a` in a flex container

Found by the landing session on 8 December 2026 on the page that tried #956
(a flex container's percentage gap; Quorvel), and older than it: `main` at
`32f024b` and `main` with #956 answer alike. In Chromium 158, a body with
`font: 10px/12px monospace`, each case in a box 300px wide.

A child of a flex container is a flex item whatever its `display` was, and
the browser gives a `span`, an `a`, a `b`, an `i` and an `em` there a box
and the computed `display: block`. Here the text is laid out and painted
where it belongs, and the element itself has no box a script can read:

| the page | asked of the inline element | here | Chromium 158 |
| :--- | :--- | :--- | :--- |
| `<div style="display:flex"><span>logo</span></div>` | its rectangle (left, top, width, height) | `0 0 0 0` | `0 0 24 12` |
| | `offsetWidth`, `offsetHeight` | `0`, `0` | `24`, `12` |
| | `getComputedStyle(span).display` | `inline` | `block` |
| | `getClientRects().length` | `0` | `1` |
| `<div style="display:flex"><div style="display:flex"><span>logo</span></div><div style="height:40px">tall</div></div>` | the rectangle of the `span` | an empty one, 33px above its case | `0 0 24 40` |
| `<div style="display:flex"><div style="display:flex"><a>one</a><a>two</a></div></div>` | the rectangles of the two `a` | both empty | `0 0 18 12`, `18 0 18 12` |
| `<div style="display:flex"><div style="display:flex"><b>bold</b><i>it</i><em>em</em></div></div>` | the three rectangles | all empty | `0 0 24 12`, `24 0 12 12`, `36 0 12 12` |

Twelve inline elements that are children of a flex container were asked
(alone, nested, beside a taller block, in an `inline-flex`, in a flex
container that is a grid item, in one that is an item of a column): all
twelve have an empty rectangle here, and none has in the browser. A `div`
in the same place, and a `span` with `display: block` written on it, have
the browser's rectangle here. A `span` in a block that is itself the flex
item is not a flex item, and has a rectangle here too (`0 0 90 12`, a pixel
taller than the browser's).

A navigation bar is the commonest such page: `nav { display: flex }` with
`a` elements in it, and a script that measures a link to place a menu or an
underline under it gets zeros.

**Still open:** ~~the rectangle (`getBoundingClientRect`, `getClientRects`,
`offsetWidth`, `offsetHeight`, `offsetLeft`, `offsetTop`) and the computed
`display` of an inline element that is a flex item. A grid item was not
asked, and is likely the same.~~ **Done in
[Phase 1276](../phases/1276-an-inline-element-that-is-a-flex-item-has-a-rectangle.md)**
([finding](../findings/1276-the-inline-flex-item-was-left-the-inline-box-it-is-in-the-tree.md)):
the layout blockifies an inline element child of a flex or grid container
(`blockified_element_item` — its own style with `display: block`, its inline
box kept as the block's inline content), and the computed-`display` read
path blockifies the element item as it already blockified the out-of-flow,
floated and generated ones. Chromium 158 measured on the suite's markup: the
row's rectangles, one client rect, `display: block`, the grid item included;
suite 990's `x8`/`x9` tolerances (`h=>24`, `h=>61`) now hold the browser's
exact 24 and 61. A split element's pieces and out-of-flow or floated
children keep their boxes; the 19-versus-20 line-height and the sub-pixel
width roundings are `main`'s own, on the controls too.

**Still open:** only the strike of the table row this task sits in: the
AGENTS.md file is over its 80,000-byte budget on `main` and
`check_docs.py` fails any pull request that grows it, so the strike is made
when the file has room (Junco's ruling of 17 December 2026, on the same
question in #1181).
