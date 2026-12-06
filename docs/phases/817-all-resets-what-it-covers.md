# Phase 817 — `all` resets what it covers

Task: row 9 of the computed-style differential's family, "`all` resets nothing"
(`docs/tasks/806-all-resets-nothing.md`). Finding 817; agent Auk.

## 1. What the row was asking for, in the numbers

CSS Cascade 5 §2: `all` sets every property it covers — everything but
`direction` and `unicode-bidi` — to the value the keyword names. In this engine
it set nothing. Phase 806's differential measured it and left the lines in the
ledger:

```
#e { margin-top: 5px; color: #123456; display: flex }
<div id=e style="all: initial">
                    jsdom 31 / Chromium 158      engine before Phase 817
margin-top          0px                        5px
color               rgb(0, 0, 0)               rgb(18, 52, 86)
display             inline                     flex
```

Twenty of the differential's 193 ledger lines were this one cause, and the
task's own note said where the fix belonged: "The keyword applied where the
cascade's winner is decided, not in the read-back path: an `all` declaration
has to be expanded into one declaration per longhand while declarations are
being collected, or the winner has to be computed from it."

## 2. Two cascades, not one

The first attempt put the expansion in `StyleResolver::resolve_style` — the
cascade that produces `ComputedStyle` and places boxes — and it was wrong
about where the bug lives, in an instructive way.

**That cascade never sees `all` for this question.** `getComputedStyle` builds
its own block of declarations (`compute_block`, `Block`, `declared_in`,
`known_properties`) and resolves each property name against *that*, with its
own `kind_of` turning `initial` / `unset` / `inherit` into a value. It does not
read `ComputedStyle`. So a fix in `resolve_style` changes the box and not one
of the twenty answers the task is about.

The `resolve_style` half is still right, and it is kept: the *layout* box comes
from that cascade, so a page whose `all` only reached the read-back path would
report correct numbers over a box drawn in the wrong place. Two resolvers, and
`all` has to be handled in both.

## 3. The read-back fix

`all` is applied while the block is built, in source order with the other
declarations, exactly as the task's note proposed:

```cpp
if (declaration.name == "all") {
    // everything the cascade has stored so far loses to it
    block.entries.erase(remove_if(... not direction, not unicode-bidi, not --*));
    block.set("all", keyword, declaration.important);
    continue;
}
```

`declared_in` then answers any covered property the block has no entry of its
own for with that keyword, and `kind_of` — which already existed — makes
`initial` the initial value, `unset` the initial or inherited one, and
`inherit` the parent's.

**The own entry must be checked first.** The wipe means an entry of the
property's own name can only be there if it was written *after* the `all`, so
it outranks it. Checking `all` first made every later declaration lose:

```
#d style="all: unset; margin-top: 11px; display: block"   11px / block  (was 0px / inline)
```

**The entry order is not source order.** A first version compared the address
of the `all` entry with the property's entry to decide which came later. The
block stores rule declarations per rule, not per declaration order within the
rule, so the comparison answered at random. Replacing it with "wipe at build
time, own entry wins" removed the ordering question entirely.

## 4. Three defects the differential caught afterwards

- **`Found::Yes` without setting `value`.** The first `declared_in` returned
  `Yes` and left `value` empty, so every covered property read `""`. A silent
  string is worse than a wrong one: it looks like "not known".
- **`border-top-width` read `3px`.** A `border-top: 4px solid red` in a rule,
  covered by `all: initial`, still answered `medium` — 3px. The width branch
  compares the *border style* to `none` to decide whether a border is drawn,
  and the keyword `initial` is not the word `none`; the style has to be
  resolved, not compared. `initial`, `unset`, `revert` and `revert-layer` all
  land on `none` (the style does not inherit), so a covered border has no
  width.
- **`revert` was filtered out.** This engine has no user sheet to revert to, so
  `revert` and `revert-layer` land on the initial value — which `kind_of` had
  already been answering one property at a time.

## 4b. The defect the landing session caught

The first head read back correctly and *drew* wrongly, and this is the part
worth keeping. `font-size`, `color-scheme` and `color` are applied **before**
`resolve_style`'s source-order loop, and the loop skips them (`if (prop ==
"font-size") continue;` and the line above it). The new `all` branch sat in the
loop and reset all three, so a `color` or `font-size` declared *after* the
`all` was never applied again:

```html
#q { all: initial; display: block; color: rgb(0, 128, 0); font-size: 30px }
```

```
                      getComputedStyle   drawn
main                  green 30px         green 30px
#817 before this fix  green 30px         black 16px
```

Two resolvers, one element, different answers — the same shape of fault as the
row itself, one level down. The fix re-applies the declarations written after
the `all` for those three properties, in their own order.

**The `font` shorthand had the same latent fault** and did not show it: it
resets `font-size` in the loop where `font-size` is skipped, so any page with
`font: …` written before a `font-size` was already drawn wrong on `main`. The
same re-apply went in for it, so this phase fixes that too.

Two smaller disagreements between the two resolvers went with it:

- **`display` had no CSS-wide keywords at all** in `resolve_style`, so an
  `all: unset` on a `div` read back `inline` and laid out as a block. It does
  not inherit, so `initial`/`unset`/`revert` are all `inline`.
- **`all: revert` was dropped** as invalid in `resolve_style` where the
  read-back path took it.

## 4c. The step back the landing session caught: `revert` is not `initial`

With the re-apply in place, `revert` was answered as "there is no user sheet,
so it lands on the initial value". That is wrong on `display`, and it is the
one place where being wrong is loud:

| rule on a `div` | `main` laid out | #817 before this fix | a browser |
| :--- | :--- | :--- | :--- |
| `display: revert` | a block | inline | block |
| `all: revert` | a block | inline | block |
| `display: none; display: revert` | nothing | inline | block |

CSS Cascade 5 §7.1: `revert` rolls the property back to the last declaration
in an **earlier origin**. This engine has no user origin, so that origin is
the user-agent sheet, and it says `div { display: block }`. `all: revert` is
precisely what a page writes to give a subtree back its default look, so
answering it with `display`'s initial value turned every block in such a
subtree inline. Where the earlier origin says nothing (`margin-top`, which no
UA rule sets) `revert` does land on the initial value, and that is unchanged.

Both resolvers needed it, and they needed it differently:

- **`StyleResolver`** collects the user-agent layer's winning declaration per
  property while it walks the matched rules (tier 0), and `revert` answers
  from that map, falling back to `initial`. `display: revert` alone now goes
  through the same path, where before the loop handed the raw keyword to
  `apply_declaration` and it was read as a keyword the chain did not know.
- **`DomStyleBindings`** has its own cascade and its own defaults table
  (`default_display`, by tag). `revert` there is a third kind — the
  user-agent layer — beside the parent's and the initial value.

**One more read-back disagreement, no step back.** After
`color; font-size: 30px; all: initial`, the box was laid out at 16px, which is
right, and `getComputedStyle` answered `font-size: 10px`, the parent's.
`font_size_px` asks the block for `font-size` and `find` answers the first
entry, which is the declaration the `all` replaced. An `all` written after a
`font-size` now wins for it in that path too, so both say 16px.

## 5. Verification

- **`make diff-computed`: 193 disagreements before, 54 after** (173 when this
  branch was cut; #809 and #818 took the rest out of the same ledger while it
  waited, and this phase's re-apply took the last twenty), ledger exact, `ok: every graded answer agrees`. The twenty lines
  this phase deleted were all `all:` questions. No answer moved the wrong
  way.
- Suite `tests/suites/817-all-resets-the-properties-it-covers.cpp`: the three
  keywords on inherited and non-inherited properties; source order within one
  block, both directions; a shorthand's longhands; `revert`; and `initial`
  against `inherit` on the same parent, which is the pair that catches a fix
  computing one value for all three; and the landing session's page, whose
  read-back answers must stay right. **It fails at its first assertion without
  the fix.**
- `./build/test_suite`: **812/812** when cut, **834/834** on the merged tree.
- `make conformance`: **1973/1973** on 62 files.
- `make reftests`: **0 REGRESSION** (333 agreeing pairs on the merged tree,
  where the run before this phase had 324).

## 6. What is left, and what it is not

The layout half is a CLI check rather than a suite assertion, and that is a
limitation worth naming: `getBoundingClientRect` answers `0,0,0,0` for every
box under this harness (measured, on a page whose boxes the CLI lays out
correctly), because the test harness gives the page no laid-out viewport.
What the suite holds is the read-back half, which is where all twenty of the
ledger lines lived. The layout half is verified here by the CLI:

```
#g { margin-top: 30px; height: 10px }
<div id=g style="all: initial">      ->  8,8,784,0     (the rule lost)
<div id=g>                            ->  8,30,784,10  (the rule kept)
```

`all: revert` reverting to a *user* sheet is not implemented, because there is
no user sheet; the row's remaining scope is that, and `all` on
`::before`/`::after` inheriting from nothing, which the block's `orphan` flag
already models for one property at a time but has no test here.
