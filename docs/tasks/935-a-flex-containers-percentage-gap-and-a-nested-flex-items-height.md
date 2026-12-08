# A flex container's percentage `gap` is not a share of its width, and an item of a flex container that is itself a flex item has no height

Measured on 8 December 2026 by the landing session against Chromium 158,
`main` at `3b6e1d5` (with Phase 921, which made a flex item's percentage
margin and padding shares of the container's width: 21 of 26 boxes of the
same page mended, none lost). Two boxes are left, and both were wrong before
it. Each container is in a `<div style="width:400px">`.

| the page | the box here: left, top, width, height | Chromium |
| :--- | :--- | :--- |
| `<div style="display:flex;height:20px;gap:5%"><div style="width:50px"></div><div id=b style="width:50px"></div></div>` | `#b`: `55 0 50 20` | `70 0 50 20` |
| `<div style="display:flex;height:20px"><div style="display:flex;width:200px"><div id=c style="margin-left:10%;width:20px"></div></div></div>` | `#c`: `20 0 20 0` | `20 0 20 20` |

The first: `gap: 5%` of a container 400px wide is 20px (CSS Box Alignment 3
§8.3: a percentage gap is resolved against the content box of the
container); here it is 5px, as if of 100. The second: the inner flex
container is stretched to the outer one's 20px, and its own item is not
stretched to it.

**Still open:** both lines.
