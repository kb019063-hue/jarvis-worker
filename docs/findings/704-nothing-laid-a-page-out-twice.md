# Finding 704 — nothing laid a page out twice

**Severity:** four layout defects, none of them new. Three are years old — they
predate this oracle because no test in the repository asks the question they fail
— and one is a missing UA default.

**Evidence:** `make reference-diff`, `tests/reference/corpus/`, Chromium
158.0.8127.0, 800×600, device scale 1, exact except where `pages.json` says
otherwise. Both columns below are *content* boxes: the reference's border and
padding have been subtracted by the harness, so the numbers are the same four
numbers `LayoutBox::dump` prints.

| page | box | reference | engine | what that means |
| :--- | :--- | :--- | :--- | :--- |
| `flex-grow-weighted` | `#a1`, `#a2` | 533.328, 266.672 | 400, 400 | `flex-grow: 2` and `flex-grow: 1` over 800px |
| `flex-grow-weighted` | `#b1`, `#b2` | 120, 680 | 400, 400 | `flex: 0 0 120px` next to a growing item |
| `flex-grow-shrink` | `#r1a`, `#r1b` | 263.328, 526.672 | 400, 400 | `flex: 1 1 auto` and `flex: 2 1 auto`, `column-gap: 10px` |
| `flex-grow-shrink` | `#r2a`, `#r2b` | 545, 245 | 400, 400 | a 300px basis beside an auto one |
| `grid-auto-flow` | `#g` | 300×54 | 300×6 | `grid-auto-rows: 24px` with two implicit rows |
| `grid-auto-flow` | `#a`…`#e` | 96×24 | 96×0 | the items of those rows |
| `grid-tracks` | `#c4` | 202.656 wide | 100 wide | `grid-column: 1 / span 2` over `100px 1fr 2fr`, `gap: 8px` |
| `grid-tracks` | `#c5` | x 210.656 | x 108 | the item after it is placed in the wrong column |
| `table-ua-spacing` | `#r1`, `#x1` | x 2, y 2 | x 0, y 0 | a separate-border table with no `border-spacing` declared |
| `table-ua-spacing` | `#x2` | 194 wide | 200 wide | the second column swallows the spacing |

## The four of them

**1. `flex-grow` is read as a flag and `flex-basis` not at all.** Every flex item
in a line is given an equal share of the container's inner measure: 400 and 400
where the weights say 533.333 and 266.667, and 400 for the item that asked to be
`flex: 0 0 120px` and to grow by nothing. Longhand (`flex-grow: 2`) and the
shorthand (`flex: 2 1 auto`) behave alike, so the loss is after the cascade, in
the distribution — `LayoutBox::distribute_justify` and the flex sizing beside
it, where `remaining` is divided by a count. `justify-content` and `gap` are
right in the same line (`flex-justify` and `flex-wrap` agree box for box), which
is what makes this worth 4 numbers rather than 40: the line is placed correctly
and sized wrongly. The 800px split also ignores the `column-gap`, so
`400 + 10 + 400` overflows the very line it is distributing within.

**2. `grid-auto-rows` never reaches the implicit rows.** The container is 6px
tall — the gap, and nothing else — and every item in it is 0 high. A row
explicitly sized by `grid-template-rows` is measured correctly (the first row of
`grid-tracks` agrees exactly), so the gap is in the implicit track's own
sizing path.

**3. An item that spans tracks is given the first track alone.** `grid-column: 1
/ span 2` across `100px 1fr 2fr` with `gap: 8px` is 100px wide in the engine and
202.656 in the reference: the span does not add the second track and the gap
between them. Its neighbour is then placed in the column the spanning item
should have occupied, so one omission moves two boxes, and the same happens in
`grid-auto-flow` (`grid-column: 2 / 4`: 96 against 198).

**4. The UA sheet does not give a table its `border-spacing: 2px`.** A page that
declares nothing about spacing puts the engine's cells at `x=0` and the
reference's at `x=2`, and hands the engine the whole 200px for the second
column. `ComputedStyle` starts `border_spacing_x` and `_y` at 0, and a declared
value is applied correctly (`table-cells`, which declares `border-spacing: 0`,
agrees to the pixel on all seven boxes) — so this is the missing hint, not a
missing property. HTML's CSS rendering section is where the hint is defined.

## What is not a defect, and took as long to find

Every cell of the first table page disagreed by 1px, in both directions, and
rows were 22 tall instead of 20. That is Chromium's UA sheet carrying
`td { padding: 1px }`, which the standard does not define: the reference's
computed style says `padding-top: 1px` on an empty `<td>` with no `cellpadding`
attribute anywhere. The page now pins `padding: 0` on cells and agrees box for
box, and `table-ua-spacing` grades the one spacing question the engine really is
missing. Two lessons the harness records rather than hides: a reference engine
is an implementation, not a standard; and *which* of the two is wrong cannot be
read off a difference — it has to be read off the property's computed value.

## What is still open

[`docs/tasks/704-the-reference-engine-laid-out-differently.md`](../tasks/704-the-reference-engine-laid-out-differently.md),
and the ledger (`tests/reference/ledger.json`): 23 of 129 boxes disagree today,
and a number that rises fails CI.
