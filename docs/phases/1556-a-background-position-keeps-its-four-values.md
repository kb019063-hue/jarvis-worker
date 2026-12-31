# A background's position keeps its four-value form

The row (`docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`)
named two pieces, both measured at `253661e` on `main` `97d3ec4` (16 December
2026): a layered `background`'s computed position out of order where a layer
names no position, and a one-layer `background` dropping a later longhand's
list. Both verify against Chromium 158 line for line on the main this pull
request branched from (`1d004a8`): the row-172 mends (the store's slots with
holes, the declared reads through `background_list_read_text`, the layer
composer, the per-layer computed fills) landed after the row's tables were
taken, and the probe pages of this phase answer Chromium's own lines —
`background: none, none right bottom` computes `0% 0%, 100% 100%` through the
attribute, `setProperty` and after `background-image: none` cuts the list;
`background: red` beside `background-position: left top, right bottom` reads
back `background: left top, right bottom red;`. The suite pins both pieces so
they stay.

What the verification probe found still open was the position grammar's own
ground, and that is this phase's work (the cause is written up in the
[finding](../findings/1556-the-position-grammar-was-two-words-wide.md)).

## The store keeps the whole position

A `<position>` is two to four components (CSS Values 4 §5.4.1): an edge
optionally offset by a length-percentage (`left 10px`), a bare `center` that
takes whichever axis the named edges leave, or a lone length that is the x
offset with the y centred. Chromium 158's store keeps the whole of it, read
horizontal part first: `center left 10px` is stored `left 10px center`,
`bottom 20px left 10px` is `left 10px bottom 20px`, and a bare `10px` is
`10px center` (`0` is `0px center`). Three components are not a position
(`right 10px bottom` refuses the declaration). `normalize_value`'s
`background-position` branch now walks the three- and four-word forms and
keeps them whole; a walk that is no position refuses, as the browser does.

The shorthand layer store had the same two-word ceiling: `background: none
left 10px top 20px, none` stored the position `left 10px` and dropped the
tail. `background_layer()` feeds its position tokens through the same walk
now, so the layer keeps `left 10px top 20px`, the declared `background`
composes `none left 10px top 20px, none`, and a size rides the whole form
(`none left 10px top 20px / cover, none`).

## The computed value resolves two components

The computed answer of the edge-offset forms is one component per axis
(CSS Backgrounds 3 §2.4): a near edge keeps the length it offsets by, a far
one is measured from the other side. Chromium 158, probed:

| the position | the computed answer |
| :--- | :--- |
| `left 10px top 20px` | `10px 20px` |
| `right 10px bottom 20px` | `calc(100% - 10px) calc(100% - 20px)` |
| `right 10% bottom 20%` | `90% 80%` |
| `right 125% bottom 20px` | `-25% calc(100% - 20px)` |
| `right 0px bottom 0%` | `100% 100%` |
| `left calc(10px + 1px) top 20px` | `11px 20px` |
| `calc(10% + 5px) center` | `calc(10% + 5px) 50%` |
| `center left 10px` | `10px 50%` |
| `left 10px top` | `10px 0%` |

A calc that holds no percentage is one length and answers its value unwrapped
(`left calc(10px + 1px)` is `0% 11px`); one that holds a percentage waits for
the box and keeps its calc. The old reader mapped a four-word position word by
word and answered four slots (`0% 10px 0% 20px`); the walk is shared with
`mask-position`'s own four-word resolver, which answered `right 10px` the
same way already and now takes the percents as arithmetic too (`right 10%`
is `90%`, where it kept the calc).

`background-position-x` and `-y` compute their own offsets
(`background-position-x: right 10px` is `calc(100% - 10px)`), and a
`background-position` the block holds as single axes composes the pair from
them — `background-position-x: right` is `100% 0%`, `background-position-y:
bottom` is `0% 100%` — where the pair answered `0% 0%` before.

## A background the grammar refuses declares no longhand

`background: red blue` is no declaration (a second colour is no `<bg-layer>`
layer), and `background: red, none right bottom` refuses its colour written
above the bottom layer. The cascade-table expander took the last colour word
of any text it could not otherwise read (`red blue` coloured the element
blue), and the strict grammar's refusal left `declared_in` answering
`Found::Unknown` for every longhand the shorthand covers — the six
list-valued computed reads came back `''` where the browser answers the
initial values. Both doors refuse now, and a refused declaration declares
nothing: the computed reads are `none`, `repeat`, `auto`, `scroll`,
`padding-box`, `border-box` and the initial position, the colour is
transparent, and `cssText` is empty — Chromium's answers.

## Where it is checked

- `tests/suites/1556-a-background-position-keeps-its-four-values.cpp` — the
  row's two pieces through their three doors, the keyword tables, the
  four-value forms computed and stored (near and far edges, percents,
  `-25%`, the zero edges, the calcs evaluated and kept), the forms in a
  shorthand layer with and without a size, the single axes and the pair they
  compose, the two refused `background`s through the attribute and a rule,
  and `mask-position`'s four-word arithmetic. Every string was read beside
  Chromium 158.0.8127.0 through `tools/watch/chrome.sh` on the probe pages
  of this phase.
- The whole engine suite (1333, with this suite in it), the conformance
  families, `wpt`, `diff-trees`, `diff-xml` and `fuzz` ran green on this
  tree; the numbers are on the pull request.

## Still open

- A position the two references disagree about is graded by Chromium alone
  here, as the row's own tables were. The `object-position` longhand shares
  the grammar and computes through the same `resolved()` entry, but its own
  answers were not separately measured this phase.
- `background-position: right 10% bottom 20px` against a *used* position
  (paint, not a computed read) is the layout's own arithmetic and was not
  touched.
