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

The numbers are **this reader's own sheet**, `kElementDefaults` in
`src/js/DomStyleBindings.cpp`, which is where the plain element of the same page
gets them: an `h1` is `2em` = 32px, a link is `rgb(0, 0, 238)`. The layout
resolver has a sheet of its own (`StyleResolver.cpp`) with 28px and `#0066cc`
in it, and an earlier draft of this phase took *its* numbers for what a script
is told -- which is the landing session's second point: a reverting `h1` read
back as 28px while the plain `h1` beside it read 32px.

| element | the sheet says | read back, before | now |
| :--- | :--- | :--- | :--- |
| `h1` | 32px, weight 700, margin 21.44px | 16px, 400, 16px | 32px, 700, 21.44px |
| `p` | margin 16px | 0px | 16px |
| `ul` | margin 16px, padding-left 40px | 0px, 0px | 16px, 40px |
| `b`, `strong` | weight 700 | 400 | 700 |
| `i` | italic | normal | italic |
| `a` | `rgb(0, 0, 238)`, underline | black, none | `rgb(0, 0, 238)`, underline |
| `td` | padding 1px | 0px | 1px |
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
that wins over its property and asks the sheet, which is how an `h1` gets 32px
and 700 back in the read-back path.

## Verification

- `tests/suites/893-all-revert-reaches-the-user-agent-sheet.cpp`: every element
  kind in the lander's table under a class rule, plus the three one-block cases
  in both directions. It fails at its first assertion without the fix.
  **Its page had a bug worth keeping noted**: a rule `#i { … }` and an element
  `<i>` with `id=i` are the same id, and the collision hid a `font-style`
  failure behind a rule that was not about the element at all.
- `./build/test_suite`: **876/876** (after `main` came in three times during
  the mend; 855/855 on the head the landing session first read).
- `make diff-computed`: **44** disagreements, ledger exact, and **the ledger is
  byte-identical to `main`'s** -- this phase changes no graded answer. (An
  earlier draft of this file said 47, and 47 was right on its own base; the
  three that went were `perspective` disagreements `main` mended, not this
  phase's.)
- `make conformance`: 1973/1973 on 62 files.
- `make reftests`: 336 agree, no regression, and the reftest ledger is
  unchanged from `main`'s.

## The landing session's four points

The 10:40 review took this back as a draft with four faults, all of them real
and all of them reproduced on `main` (`79f3e55`) before they were mended:

1. **Margins were read back and not laid out.** `user_agent_value` answered
   `margin-top: 16px` for an `h1`, and the resolver's sheet holds only
   `margin: 16px 0` — a shorthand its `ua_values` map never took apart, so
   `revert` on `margin-top` missed it. The map now expands the sheet's
   shorthands into longhands (`expand_shorthand` in `ua_values`). An `h1` is at
   y16 and a `p` at y67, the row's own numbers.
2. **The read-back used the wrong sheet.** `user_agent_value` carried its own
   copy of the numbers (28px, `#0066cc`), so a reverting element and the plain
   element beside it were two different pages. The reader now answers `revert`
   from the sheet it cascaded -- the winning layer-0 declaration for the
   property, kept on the `Block` -- and `user_agent_value` is only the fallback
   for what no rule spells out (`display`, `default_display`). The numbers in
   the table above are that sheet's.
3. **`font-size: 30px; all: unset` was still 30px.** `apply_longhand`'s answer
   for `inherit` is "leave what is there", and what was there was the block's
   own 30px. Worse, `font_decls` is applied *before* the copies of the
   inherited values were taken, so the copy was 30px too. The copies are taken
   before that pass now, and the `all` loop restores `font-size` and `color`
   from them. It is a 20px line, as a plain `div` is. (`background-color` under
   `all: initial` was equally broken and had been all along: the property had no
   CSS-wide keyword handling at all, so 3a was not a `revert` fault.)
4. **Inherited properties under `all: revert` became initial** -- a step back
   from `main`, and the worst of the four. CSS Cascade 5 §7.3.1 makes `revert`
   `unset` where the earlier origin says nothing, and `unset` on an inherited
   property is the parent's. `user_agent_value` answered the *initial* value
   for `font-weight` and `font-style` on every element, which is not what the
   sheet says, so `revert` never fell through. A span under a parent that sets
   its colour, size, weight, style, alignment and line-height now reads exactly
   what the plain span beside it reads.

## The pair page

The suite's section 4 is the landing session's shape: each `all` case beside
the plain element it must equal, inside a parent that sets every inheritable
property. The first suite had every element directly under `body`, where
nothing is inherited, and so could not have caught point 4. On that page
`all: revert` and `all: unset` now agree with the plain element on all six
properties; `all: initial` does not, and must not -- it is the initial value,
not the parent's.

## What is left, and what it is not

`getComputedStyle(document.body).color` reads `rgb(0, 0, 0)` while text paints
`#222222`, on `main` as well as here — a disagreement between the read-back
resolver's body default and the painting path's, older than this phase and not
touched by it. It is why `all: unset` on an element whose parent is `body`
reads black and draws `#222222`; both are "the parent's colour", and which
parent value is right is that other row's question.
