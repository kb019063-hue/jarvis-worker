# Finding 832 — the viewport was not the root box, and the branch that ate the keyword

Phase 832 (`background-attachment`) found two things worth keeping.

## 1. The root box's border box is not the viewport

The first cut read the viewport as `root_box->dimensions.border_box()`. It
came out `40x0` on a page whose only child is absolutely positioned: the
root box is laid out like any block, its height is its **in-flow content's**
height, and an out-of-flow child contributes none of it. A page of absolute
positioning — exactly the pages a background-attachment suite is made of —
has a root box that is nothing like the window the CSS spec means by
"viewport".

The viewport already existed: `Document::viewport_width/height` (what
`window.scrollX` reads), set by the shell and by the iframe builder — but
not by `LayoutTree::build` itself, so a layout built outside the shell
(suites, subdocuments) carried a document whose viewport was still zero. The
repair is one line at the top of `LayoutTree::build` —
`document->set_viewport_size(viewport_width, viewport_height)` — and
`DisplayList::build` reads it back through the root box's element's owner
document. A `DisplayList` now says which viewport it was built against, and
`background-attachment: fixed` is the first reader.

Rule of thumb the suite pins: **anything that needs "the window" asks the
document, not the layout tree** — the tree is the content's shape, and the
content does not fill the window.

## 2. The shorthand branch that accepted the keyword was also hiding `auto`

The shorthand's token loop had one branch for everything that carries no
paint yet:

```cpp
if (lower == "fixed" || lower == "scroll" || lower == "local" || lower == "auto") {
    // Attachment keywords are accepted and carry no paint yet; `auto`
    // outside a size slot is nothing either.
    continue;
}
```

Splitting that branch was the whole implementation of the shorthand half:
the three attachment keywords become `piece_attachment`, while `auto` must
**stay refused outside a size slot** — in the `<bg-size>` grammar `auto` is
a size component, and a bare `auto` elsewhere is nothing the resolver reads.
The old comment said both truths in one breath; claiming one keyword meant
unstating the other. The refusal list is what keeps
`background: url(x) fixed auto` from claiming `auto` as anything.

The parse-time validator needed the same property added to its comma-list
set (finding 826's first part, again): the longhand is a list now, so
`background-attachment: fixed,scroll` dies at parse time unless the
validator knows the property takes lists.
