# `getComputedStyle` answers for an element of a document that has no window, where the browser gives the empty string

Found by the landing session on 13 December 2026 while it tried #924 (media
queries), on `main` at `5da8354`: no pull request brought it.

A document made by `document.implementation.createHTMLDocument()` or by
`new DOMParser().parseFromString(…, "text/html")` has no window
(`defaultView` is `null`, here and in the browser). In Chromium 158 the page's
`getComputedStyle(element)` on an element of such a document returns a
declaration whose every value is the empty string: nothing is rendered there,
so nothing is computed. Here the element is styled as if it were in a window:
its own document's style sheets are applied, and their media queries are
answered.

```js
var d = document.implementation.createHTMLDocument("x");
var t = d.createElement("div"); d.body.appendChild(t);
var st = d.createElement("style"); st.textContent = "div { margin-left: 9px }"; d.head.appendChild(st);
var s = getComputedStyle(t);
console.log(JSON.stringify(s.marginLeft), JSON.stringify(s.display), s.length);
```

| the `div`, in a document of `createHTMLDocument` or of `DOMParser` | Chromium 158: `marginLeft`, `display`, `length` | `main` `5da8354` |
| :--- | :--- | :--- |
| no sheet reaching it | `""`, `""`, 0 | `"0px"`, `"block"`, 2 |
| under `div { margin-left: 9px }` in a style element of that document | `""`, `""`, 0 | `"9px"`, `"block"`, 3 |
| for comparison, an element that is in no document at all | `""`, `""`, 0 | `""`, `""`, 0 |

So the case beside it is right already, and it is the answer wanted here.
On the page `mqd` of the landing session's note 7664731878 in #924 this is 94
lines of 95 for each of the two kinds of document: an `@media` rule and a
style element's `media` in such a document reach the element (`"9px"`,
`"7px"`), or do not (`"0px"`), where the browser has `""` every time.

## What a mend wants

What an element in no document gets, when the element's document has no
window: the empty string for every property and a `length` of 0. A document a
frame has left is the neighbour to ask with it.

## Files

`src/js/DomWindowBindings.cpp` (`getComputedStyle`), `src/js/DomStyleBindings.cpp`

## Described in

#924, comment 7664731878 (13 December 2026): the table's two rows "a document
of createHTMLDocument" and "a document of DOMParser"

## Phase 1111 and what remains

Phase 1111 ([phase](../phases/1111-windowless-computed-style.md),
[finding](../findings/1111-windowless-computed-style.md)) makes a declaration
created in the still-live page realm empty for a connected element in a
windowless document, including pseudo-elements and a removed frame's element.
That declaration is live across adoption into the page and back.

**Still open:** a declaration created by the frame's own
`frame.contentWindow.getComputedStyle(element)` before frame removal keeps
stale values afterwards; the frame realm shuts down and the computed-style
read path does not run. Its method functions also answer `undefined`. Junco's
225-reading independent browser trial found eight stale readings; the smaller
`tests/dom/1111-child-realm.html` and `.js` show five removed-child readings
and an adopted-child method mismatch. Chromium returns the empty declaration
after removal and a live one after adoption. This shares the frame wrapper
lifetime issue ([task](1111-a-removed-frames-document-loses-its-accessors.md));
the separate computed `cssText` difference is
[here](1111-computed-style-csstext-is-not-empty.md).
