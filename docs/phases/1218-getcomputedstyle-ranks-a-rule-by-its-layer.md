# Phase 1218 — `getComputedStyle` ranks a rule by the cascade layer it stands in

- **Finding:** [1218 — The computed cascade did not know the layers](../findings/1218-the-computed-cascade-did-not-know-the-layers.md)
- **Task:** [What is painted and what `getComputedStyle` says disagree about cascade layers, `revert-layer` and `revert`](../tasks/999-what-is-painted-and-what-getcomputedstyle-says-disagree-about-layers.md) (row 88)
- **Suite:** `tests/suites/1218-a-layer-decides-what-is-computed.cpp`
- **Pull request:** `#1218`
- **Date:** 2026-12-19

## What the row asked

The row is the one the landing session wrote on 9 December from a page that
tried `:host()`: what is painted and what `getComputedStyle` answers are two
cascades, and each knows something the other does not. What is painted knew
`@layer` and their order; what is computed did not, and ranked a layered rule by
its specificity as if the layer were not there. Re-measured on `9cdd652`, nine
of the row's eleven cascades were still wrong — the layers on the computed side
(rows 1–5 and 10), `revert-layer` and `revert` on the painted side (rows 8 and
9), and the paused animation on both (row 11).

This phase does it in both walks: the layers, and their order, in
`getComputedStyle` — and, with them, `revert-layer`, which only means anything
once there are layers to roll back through — and then the same two keywords
where the painting cascade settles the colour, which is the one property it
does not take from its own loop.

## What changed

`compute_block` in `src/js/DomStyleBindings.cpp` walked the sheets and pushed
every matched declaration with the origin it came from, its specificity and its
position; the sheet's `@layer` was walked into as though it were a `@media` that
always matched. It now carries the layer a rule stands in with the declaration:

- **The document's layer order is built as the sheets are collected.** A layer
  takes its place where it first appears — a `@layer a, b;` statement, a
  `@layer name { … }` block, or the first rule inside one — in the order the
  cascade takes its sheets (an import at the import's place, a `<style>` in tree
  order, then what a script adopted). A layer nested in another takes its place
  after its parent's own position among its siblings and before the next
  top-level layer, which first-appearance order gives for free; an `@layer { … }`
  with no name is a layer all the same and is given a name of its own.
- **A declaration's layer is a path, not a number** (`Matched::css_layer`): one
  number per level, saying where that layer first appeared among its siblings.
  An empty path is a rule of no layer, which is the ranking that matters most —
  CSS Cascading 5 §6.4.4 puts a layered declaration *below* an unlayered one,
  and an earlier layer below a later one.
- **The sort compares the layer before the specificity, and reverses it for
  `!important`.** For the author origin's important declarations the order is
  the other way round, so that an early layer's `!important` cannot be overruled
  by a later layer's — which is row 3, and row 4's `@layer a, b;` deciding the
  two blocks that follow it.
- **A layer's own declarations rank above the layers nested inside it**
  (row 10): `@layer a { @layer c { … } .p { … } }` ranks `a`'s own `.p` above
  `a.c`, which is what Chromium 158 answers and what first-appearance order does
  not give by itself, so the comparison treats a path as ending below its own
  children.
- **`revert-layer` rolls a property back to the layer below the declaration's**
  (rows 6 and 7). It was read as `unset`, so a layer's rollback gave the initial
  value instead of the value of the layer below it. The layers are applied in
  their order, so what the block already holds for the property *is* the value
  below — but only when it came from a lower layer of the same origin, or from a
  lower origin, which is why the loop remembers where each value it stores came
  from (`placed`: the origin and the layer path). A property with nothing below
  keeps the keyword, and `unset` answers it, which is the rollback past the
  author origin.

The painting cascade (`src/css/StyleResolver.cpp`) already knew the layers, and
its own loop already answered `revert`; what it did not answer was `revert` or
`revert-layer` in `color` and `color-scheme`, because those two are settled
above its loop, in a pass of their own:

- **The settlement is a walk, not a list.** `apply_all` applied every `color`
  and `color-scheme` declaration in order, so a `revert-layer` was applied as a
  value and the earlier author declaration stayed. `settle_settled` walks the
  same declarations where `apply_reverted` and `layer_rank` are in reach, and
  asks the keyword where the colour is.
- **`revert-layer` rolls back only to a place strictly below it.**
  `settled_rank` remembers, for each declaration of the pass, its origin and
  layer path — the style attribute is the author origin's top tier and ranks
  above every layer of the sheet. The last applied declaration is kept, and the
  keyword rolls back to it only when it ranks strictly below; otherwise the
  rollback passes out of the author origin. Without that comparison rows 6 and 7
  would be right in what is computed and wrong in what is painted, which is the
  same disagreement this phase is about, the other way round — and it is how
  attempt one failed.
- **`revert` with `!important`** (row 9) needed nothing beyond the same walk:
  the main loop never saw the declaration, so the keyword never reached
  `apply_reverted`.

The landing session's first look at this head found two things wrong with that
cut, both of them measured against Chromium 158 and both in `color`:

- **`color` is inherited, and a rollback out of the author origin is `unset`**
  (CSS Cascade 5 §7.3.1), which for `color` is the parent's. `apply_reverted`
  answers `initial` where the user-agent sheet says nothing, so three spans
  under a parent whose colour is not the body's read black where the browser
  paints the parent's. The settlement restores the inherited copy
  (`inherited_color`, `inherited_dark_color_scheme`) instead — the same trap
  finding 893 recorded for `all: revert`, met again.
- **`revert-layer` rolls back past the whole layer,** not only past the last
  declaration applied: in `@layer a { #p { color: A } } @layer b { #p { color: B }
  #p { color: revert-layer } }` the keyword's own layer holds `B`, and the
  answer is `A`. Keeping one place per property was not enough, so both
  cascades now keep the values they have stored, in cascade order — the painted
  one in `settle_settled`'s `Applied` lists (one per importance, since an
  `!important` declaration does not roll back onto a normal one), the computed
  one in `placed` as a list of `Placed` — and the keyword discards everything at
  or above its own place before it lands.

## Measurements

The row's eleven cascades, asked of this engine with
`build/litebird --run-script` (computed) and `--dump-paint` (painted), on
`9cdd652` and on this head. A is `rgb(255, 0, 0)`, B is `rgb(0, 0, 255)`, black
is the body's:

| row | the sheet | Chromium 158 | computed before | computed now | painted |
| ---: | :--- | :--- | :--- | :--- | :--- |
| 1 | `@layer a{#p{color:A}} .p{color:B}` | B | **A** | B | B |
| 2 | `.p{color:B} @layer a{#p{color:A}}` | B | **A** | B | B |
| 3 | `@layer a{.p{color:A!important}} #p{color:B!important}` | A | **B** | A | A |
| 4 | `@layer a,b; @layer b{.p{color:A}} @layer a{#p{color:B}}` | A | **B** | A | A |
| 5 | `@supports (color:red){@layer s{#p{color:A}}} p.p{color:B}` | B | **A** | B | B |
| 10 | `@layer a{@layer c{#p{color:A}} .p{color:B}}` | B | **A** | B | B |
| 6 | `@layer a{#p{color:A}} @layer b{#p{color:revert-layer}}` | A | **black** | A | A |
| 7 | `#p{color:A}`, `style="color:revert-layer"` | A | **black** | A | A |
| 8 | `#p{color:A} #p{color:revert-layer}` | black | black | black | black |
| 9 | `#p{color:A} .p{color:revert!important}` | black | black | black | black |
| 11 | `@keyframes k{from{color:A} to{color:A}} #p{animation:k 100s paused; color:B}` | A | **B** | **B** | **B** |

Ten rows agree in both walks, and the tenth is the last thing this phase
changed: rows 1, 2, 3, 4, 5, 6, 7 and 10 are the browser's answer in what is
computed, rows 8 and 9, which were right there before, are still right there and
are now right in what is painted too, and rows 1, 3, 6, 7 and 10 are also right
in what is painted. Only row 11 — the paused animation's value — is still the
engine's own answer on either side.

- `make test`: **1,099 suites, all passed**, cross-origin 114 checks, 0
  failures.
- `make diff-values` 200 cases / 5,626 answers; `diff-computed` 2,646 (36
  excluded); `diff-rules` 7,706; `diff-style-api` 4,340 (73 excluded) — no
  disagreement, no new exclusion, every ledger exact.

The suite asserts the painted colour beside the computed one for rows 1, 3, 6,
7, 8, 9 and 10, with the same eleven sheets the probe used: the painting cascade
is a second walk of the same declarations, and the assertions are there so that
neither walk can be made right by breaking the other — which is exactly what the
first attempt at the painted half did, leaving rows 6 and 7 right where they
read and wrong where they are painted.

The landing session's five cases are in the suite too: the same layer's earlier
rule (`t5`), and the parent's colour under `revert` and `revert-layer`, in a
layer and in the style attribute (`t6`), each read and painted.

## Still open

- **The paused animation's value, in both** (row 11): an animation that is
  paused at its start has applied its keyframe's value already, and neither
  cascade consults the animation's effect stack at all. That is the animation
  machinery, not the layers, and it is the row's own next slice.
- A layer declared inside a `@media` whose query does not match gets no place in
  the order here, because the block is only walked when the query matches. Not
  measured against the references yet, and not claimed.
