# Finding 1667 — a flex container laid its items out in document order

`layout_flex` filtered a flex container's children into `in_flow` in the order of the DOM,
and never read `order`. The style carried the value (`StyleResolver`), so `getComputedStyle`
was right, which is why the defect looked like a computed-style matter at first.
Measured on `main` at `786f5e2` against Chromium 158.0.8127.0, a 300px row of `div`s with
`order:2` 50px then `order:1` 30px put the first item at x=0 in the engine, x=30 in the
browser. The fix is the one stable sort in Phase 1667; the `row-reverse` case already agreed,
because it reverses the same list.

What the finding does not settle: the paint and hit-test order of the items. CSS Flexbox 1
§5.4 says `order` also changes the order the items are painted in, and the engine still paints
the children in document order. That was not measured in this phase, and nothing here claims it.
