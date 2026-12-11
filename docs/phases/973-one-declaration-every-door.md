# Phase 973 — one declaration, every door it can be written at, by three implementations

Twelve lanes asked **what** a declaration is: its computed value (806), what a
`CSSStyleDeclaration` a script writes does (814), what a `style` attribute's text
parses to (847), what a stylesheet's rule list holds (853), a range, a selection, the
objects a tree hands out, a dispatch, a form, a refusal. This one asks what a
declaration gives **back**, and it asks it through every door the platform offers:

- `style.setProperty(p, v)` then `getPropertyValue(p)`;
- `style.cssText = 'p: v'` then the same;
- `setAttribute('style', 'p: v')` then the same;
- `sheet.insertRule('x { p: v }')` then the rule's `style` and `cssText`;
- `getComputedStyle(el).getPropertyValue(p)`;
- `style.length` and `style.item(i)`, and the priority;
- and the fixed point — write `cssText`, read it, write *that* somewhere else, and it
  must not change again.

## The shapes: structures, not tokens

A value is interesting where it is not one token but a **structure**:

- a shorthand that must be **reordered** — `columns` is `column-width || column-count`
  in the grammar, so `2 100px` is stored and serialised as `100px 2`, and the two
  longhands must be set from it;
- a shorthand that must be **split** — `grid-area: a / b / c / d` into four
  longhands; `overflow: hidden auto` into `overflow-x` and `overflow-y`;
- a shorthand that must be **promoted** — `flex: 1` reads back `1 1 0%`, because
  `flex-basis` defaults to `0%` once `flex-grow` is given a number;
- a value with **no single-length form** — a two-axis `border-radius`,
  `50% / 25%`, whose four corners are each two radii;
- values that are **normalised** — `0` becomes `0px`, `RED` becomes `rgb(255, 0, 0)`,
  `hsl(0, 100%, 50%)` becomes the same `rgb(...)`, `+1px` becomes `1px`, `.5px`
  becomes `0.5px`;
- and `font` with a line-height after a slash, which must round-trip through
  `cssText` unchanged.

## The result

[Finding 973](../findings/973-what-a-value-gives-back.md) records it: **4,626
answers graded, 0 excluded, 200 disagreements**, in three causes, two of which are
since closed — Phase 983 took the `columns` shorthand, taking the ledger to 602, and
Phase 996 took the elliptical `border-radius`, taking it to 200. The row this lane
leaves open is the unclosed `calc(`.

| cause | answers | refs | engine |
| :--- | ---: | :--- | :--- |
| a `columns` shorthand is kept as text and its longhands stay empty | 479 | `2 100px` reads `100px 2`, `column-count` `2`, `column-width` `100px` | `2 100px` reads `2 100px`, both longhands `''`; `columns: 2 3` is kept where the references drop it |
| a two-axis `border-radius` is dropped | 402 | `50% / 25%` reads back as itself, through every door | `''` — and in a rule the declaration is deleted |
| an unclosed `calc(1px` is dropped | 200 | kept as `calc(1px)` | `''` |

The third is the one to read twice. **The specification is on the engine's side** —
`calc(` without a closing parenthesis is not a valid value and a declaration setter
should reject it — but both references keep it, so the differential grades what they
produce, and the row records the disagreement rather than an expectation invented
here. That is the rule the lanes run on: an expectation is what the shipping
references produce, and where they are wrong in the same way the ledger says so.

The `columns` case is worth reading too, because the *text* is right in three of the
six shapes and the **longhands** are empty in all six. A page that sets
`columns: 2 100px` and then reads `column-width` gets nothing from this engine and
`100px` from both references.

## The probe

38 questions on one page, then 22 harder ones: jsdom 31.0.0 and Chromium 158.0.0
agreed on 38 of 38 and on 22 of 22 — including `flex: 1 → 1 1 0%`, `font` with its
slash, `grid-area` into four longhands, `place-items`, `border-spacing: 1px`,
`transition`, `background` with a `url()`, `inset`, `margin-inline`, and the priority
`!important`. This engine disagreed on **13 of the 38**, and all 13 are the two
causes above.

## What it is not

- No `@supports`, `@media` or `@layer` interaction: the lane writes declarations
  directly, so nothing is resolved by a cascade decision.
- No custom-property substitution (`var(--w)` is asked as a *value to keep*, not as
  one to resolve).
- No `!important` in the cascade beyond the priority a declaration carries.
- No `revert`/`revert-layer`, and no registered custom properties
  (`@property`).

## Where it runs

`make diff-values`, `make diff-values-write`, `make diff-values-mutation`,
`make values-selftest`. CI's job — *CSS and DOM object models, against two
implementations* — runs all thirteen lanes: 2,600 pages, about four minutes. The
ledger `tests/computed/values-ledger.txt` held 1,081 lines when this phase wrote it; Phase
983 closed the `columns` cause and it holds 602 — a debt may only fall.
