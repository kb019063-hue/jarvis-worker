# Finding 937 — one table, read by neither path

**Phase:** [`docs/phases/937-the-deprecated-system-colours.md`](../phases/937-the-deprecated-system-colours.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md)
**Found by:** `make reftests`, the corpus of Phase 714; `docs/findings/714-the-engine-disagreed-with-itself-on-199-pairs.md`
§1 named the family and the cause without fixing it

## What was wrong

Two paths of one component disagreed about the same nine characters, and both
of them were wrong.

`@supports (color: ActiveBorder)` **entered its block**. `CssParser::supports_declaration`
takes the property name, finds `color` in its list of supported properties, and
asks `css_keyword_value_is_valid("color", "activeborder")` — which has no
keyword table for `color` at all, so it answers true, which is also what the
specification says a user agent that supports the keyword must answer.

`background-color: ActiveBorder` **was dropped**. `StyleResolver` asks
`Color::looks_like_color` whether the value is a colour, and that function knew
`transparent`, `currentcolor`, the colour functions and the 148 named colours.
`ActiveBorder` is none of them, so the declaration was invalid and the element
painted whatever was already there.

So a page could be told "yes, I support this colour" and then not paint it, in
the same rendering pass. Finding 714 §1 measured the shape of the failure and
said what would fix it: *"Either answer is fine; disagreeing with itself is not."*
The engine could have treated all of them as `unset`, which CSS Color 4 §6.2
allows, and answered `CSS.supports` false to match. It did neither.

## Why one table and not twenty-three bugs

`deprecated-sameas-001` to `-023` are one test with different colour names. Each
paints a box in a deprecated system colour beside a box in the colour it is
supposed to equal, and each reference page is one flat colour. None of them
needs an engine that models a desktop's theme; they need the mapping in
CSS Color 4 §6.2's table and nothing more.

## The defect was invisible on the pair that looked like a pass

`deprecated-sameas-006` (`ButtonShadow` against `ButtonFace`) was not in the
ledger when this phase began. Both of its boxes were invalid declarations
dropped in the same way, so both painted the page's white background and the
pair *agreed*. It was a false pass, and it only came apart when the table gave
`ButtonShadow` a value: the first version of the table made it `ButtonBorder`
by the look of the name, and the pair failed with a 122/255 delta across every
row below the first box. CSS Color 4 §6.2 makes `ButtonShadow` the darker part
of `ButtonFace`; the darker part of a face that is its own backdrop is the face.

An oracle that counts pairs which agree cannot see two identical mistakes, and
this one could not. The suite this phase adds asks the names of the table one at
a time, and a deprecated name against its replacement, so the next `ButtonShadow`
is caught by an assertion and not by a pixel count.

## What was done

- `system_color_value` in `src/common/Color.cpp`, beside `named_color_value`,
  holding §6.2's table; `parse_color_impl` resolves a system colour where it
  resolves a named one, and `Color::looks_like_color` asks it too, which is what
  makes `background: ActiveBorder` shorthand-split into a colour instead of a
  length.
- The `@supports` half needed no change: `css_keyword_value_is_valid` returning
  true for an unknown `color` keyword is what the specification asks of a user
  agent that supports the keyword, and now the engine does support it.
- 21 pairs deleted from `tests/wpt-reftests/ledger.txt`; `make reftests` went
  from 336 agreeing to 357.
