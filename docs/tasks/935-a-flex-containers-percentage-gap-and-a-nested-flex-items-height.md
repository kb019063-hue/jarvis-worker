# A flex container's percentage `gap` is not a share of its width, and an item of a flex container that is itself a flex item has no height

Measured on 8 December 2026 by the landing session against Chromium 158,
`main` at `3b6e1d5` (with Phase 921, which made a flex item's percentage
margin and padding shares of the container's width: 21 of 26 boxes of the
same page mended, none lost). Two boxes were left, and both were wrong
before it. Each container is in a `<div style="width:400px">`.

| the page | the box here: left, top, width, height | Chromium |
| :--- | :--- | :--- |
| `<div style="display:flex;height:20px;gap:5%"><div style="width:50px"></div><div id=b style="width:50px"></div></div>` | `#b`: `55 0 50 20` | `70 0 50 20` |
| `<div style="display:flex;height:20px"><div style="display:flex;width:200px"><div id=c style="margin-left:10%;width:20px"></div></div></div>` | `#c`: `20 0 20 0` | `20 0 20 20` |

The first: `gap: 5%` of a container 400px wide is 20px in Chromium, a share
of the container's own width; here it was 5px, as if of 100. The second: the
inner flex
container is stretched to the outer one's 20px, and its own item was not
stretched to it.

Phase 956 took both lines: the percentage is kept and resolved against
the content box in the gap's own axis at layout (`gap: 5px` still lays
out at 5), and a stretched flex item that is itself a flex container
re-flows at the stretched size so its own items stretch to it — both
rows re-measured off `--dump-layout` as Chromium has them
([phase](../phases/956-a-percentage-gap-is-a-share-of-the-width.md),
[finding](../findings/956-a-gap-was-a-raw-number-and-a-stretched-item-was-not-re-flowed.md)).

**Still open:** nothing.
