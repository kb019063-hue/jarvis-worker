# Phase 893 — `all: revert` reaches the user-agent sheet

## What was wrong

Two step backs of mine, both found by the landing session and both rows in
"Open tasks" (`docs/tasks/861-all-revert-…`). Phase 817 taught `revert` to mean
"the user-agent layer" and then answered it correctly for `display` only.

**The first.** `font-size`, `color` and `color-scheme` are settled *above* the
cascade's source-order loop, and the loop skips them. The `all` branch sat in
the loop, so `all` never reached those three at all; `reapply_after` only puts
back declarations written *after* the `all`, and under `.r { all: revert }`
there are none. An `h1` therefore kept nothing of the sheet:

| element | the sheet says | read back, before | now |
| :--- | :--- | :--- | :--- |
| `h1` | 28px, weight 700, margin 16px | 16px, 400, 16px | 28px, 700, 16px |
| `p` | margin 16px | 0px | 16px |
| `ul` | margin 16px, padding-left 40px | 0px, 0px | 16px, 40px |
| `b`, `strong` | weight 700 | 400 | 700 |
| `i` | italic | normal | italic |
| `a` | `#0066cc`, underline | black, none | `rgb(0, 102, 204)`, underline |
| `pre` | monospace, `white-space: pre` | serif, normal | monospace, pre |

**The second.** In one block, `font-size: 30px; all: revert` was undone for
`getComputedStyle` and not for layout and paint: the box was drawn at 30px type
and a script was told 16px. `color` and `background-color` the same. The `all`
reset the property; nothing reset the value the *drawing* path had already
taken.

## What was done

**`all` answers the three properties it used to skip.** `font-size`, `color`
and `color-scheme` are applied from the `all` branch itself, in its own
source-order position, and the declarations written after it are re-applied over
them. `unset` is answered by the property's inheritance: `inherit` for an
inherited one, the initial value otherwise — leaving the value alone was only
right when nothing earlier in the same block had set it, and something usually
had.

**The inherited copies are kept.** `style.color`, `style.font_size` and
`style.dark_color_scheme` are captured before the three early passes overwrite
them, because `apply_longhand`'s answer to `inherit` is "leave what is there",
which by then is the block's own value.

**The read-back resolver gets a real user-agent table.** `DomStyleBindings`
answered `revert` with `display` alone and the initial value for everything
else. `user_agent_value()` now mirrors the sheet in `StyleResolver` for the
properties the two cascades share.

**Three paths that re-read the block were taught about `all`.** `font_size_px`,
`font_weight_of` and the `all` entry in `declared_in` each walked the block
themselves and read a `revert` as a literal value. Each now takes the `all`
that wins over its property and asks the sheet, which is how an `h1` gets 28px
and 700 back in the read-back path.

## Verification

- `tests/suites/893-all-revert-reaches-the-user-agent-sheet.cpp`: every element
  kind in the lander's table under a class rule, plus the three one-block cases
  in both directions. It fails at its first assertion without the fix.
  **Its page had a bug worth keeping noted**: a rule `#i { … }` and an element
  `<i>` with `id=i` are the same id, and the collision hid a `font-style`
  failure behind a rule that was not about the element at all.
- `./build/test_suite`: **855/855**.
- `make diff-computed`: **47** disagreements, ledger exact, and **the ledger is
  byte-identical to `main`'s** — this phase changes no graded answer.
- `make conformance`: 1973/1973 on 62 files.
- `make reftests`: 333 agree, no regression.

## What is left, and what it is not

`getComputedStyle(document.body).color` reads `rgb(0, 0, 0)` while text paints
`#222222`, on `main` as well as here — a disagreement between the read-back
resolver's body default and the painting path's, older than this phase and not
touched by it. It is why `all: unset` on an element whose parent is `body`
reads black and draws `#222222`; both are "the parent's colour", and which
parent value is right is that other row's question.
