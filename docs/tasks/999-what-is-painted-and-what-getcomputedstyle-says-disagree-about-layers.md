# What is painted and what `getComputedStyle` says disagree about cascade layers, `revert-layer` and `revert`: each is right where the other is wrong

Found by the landing session on 9 December 2026 on the page that tried #909
(`:host()` counts its argument; Gannet), and older than it: `main` at
`a7a3bce` and `main` with #909 answer alike. In Chromium 158. The element
is `<p id="p" class="p">` in a `<div>`, with no shadow tree anywhere near
it; "painted" is the colour of its text in `build/litebird --dump-paint`,
"computed" is `getComputedStyle(p).color`; A and B are two colours, and
black is the body's.

| the sheet | Chromium 158 | painted here | computed here |
| :--- | :--- | :--- | :--- |
| `@layer a{#p{color:A}} .p{color:B}` | B | B | **A** |
| `.p{color:B} @layer a{#p{color:A}}` | B | B | **A** |
| `@layer a{.p{color:A!important}} #p{color:B!important}` | A | A | **B** |
| `@layer a,b; @layer b{.p{color:A}} @layer a{#p{color:B}}` | A | A | **B** |
| `@supports (color:red){@layer s{#p{color:A}}} p.p{color:B}` | B | B | **A** |
| `@layer a{#p{color:A}} @layer b{#p{color:revert-layer}}` | A | A | **black** |
| `#p{color:A}`, and `style="color:revert-layer"` on the element | A | A | **black** |
| `#p{color:A} #p{color:revert-layer}` | black | **A** | black |
| `#p{color:A} .p{color:revert!important}` | black | **A** | black |
| `@layer a{@layer c{#p{color:A}} .p{color:B}}` | B | **A** | **A** |
| `@keyframes k{from{color:A} to{color:A}} #p{animation:k 100s paused; color:B}` | A | **B** | **B** |

Eleven of 32 cascades asked; the other 21 (specificity, order, `!important`,
`:where()`, `:is()`, `:not()`, `@media`, `@scope`, an inline style against a
rule, a layered `!important` against an inline one) are painted and
computed as Chromium has them.

**Re-measured on `9cdd652`**, twenty-five days after the table above, with
`build/litebird --run-script` for the computed colour and `--dump-paint` for the
painted one: nine of these eleven rows are still wrong, and not the same nine.
Computed is wrong on rows 1, 2, 3, 4, 5, 6, 7, 10 and 11; painted is wrong on
rows 8, 9 and 11. Row 10 (`@layer a{@layer c{…} .p{…}}`) now paints as
Chromium does, and rows 8 and 9 now compute as Chromium does — but no row whose
answer the layers decide has moved: every one of them is still right on one
side and wrong on the other, or wrong on both.

So the two do not run one cascade. What is painted knows the layers and
their order, and does not know `revert-layer` in a sheet with no layer nor
`revert` with `!important`. What is computed knows those two, and in these
five ranks a layered rule by its specificity, as if `@layer` were not there. A
script that reads a colour and a person who looks at the page see two
different pages.

```
printf '<!doctype html><style>@layer a{#p{color:rgb(10,4,0)}} .p{color:rgb(10,2,0)}</style><p id="p" class="p">q1x</p>' > /tmp/l.html
printf 'console.log(getComputedStyle(document.getElementById("p")).color);' > /tmp/l.js
build/litebird --run-script /tmp/l.js /tmp/l.html    # rgb(10, 4, 0); Chromium: rgb(10, 2, 0)
build/litebird --dump-paint /tmp/l.html | grep q1x    # Color: #0a0200, as Chromium paints it
```

**Still open:** one cascade for what is painted and what is computed: the
layers and their order in `getComputedStyle`; `revert-layer` where there is
no layer, and `revert` with `!important`, in what is painted; a layer
inside a layer against its parent layer's own rule, in both; and the value
of an animation that is paused, in both.
