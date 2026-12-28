# Finding 790 — the zero was hiding a property with no grammar

Status: **resolved**. A column rule's width is no longer zeroed when no
`column-rule-style` is drawn, and a declared value is now checked as an
outline's width is. What is still open is not this defect: the computed-style
code answers `var()`, `env()`, `min()`, `clamp()`, viewport units and a
negative `calc()` as the text that was written for any width, the `column-rule`
shorthand is not taken apart, and `el.style` reads `-0px` and an unfolded
`calc()` back for all three widths. Phase 790,
`docs/phases/790-a-column-rules-width-is-not-zeroed-by-its-style.md`.

## The finding

The task was one sentence long: *a fix narrows the same condition — a border is
the only width the drawn style decides.* It was right about the defect, and
right that `drawn_decides` in `resolved()`'s `-width` branch is where the
decision goes. It could not say what else the branch was doing: its table had
the rows that show the zeroing and no others.

`column-rule-width` was the only property that reaches that branch and had no
rule of its own in `property_rules()`, the table `normalize_value()` consults
for every declaration it stores. A property with no rule is stored without a
grammar — in a stylesheet as it was written, through `el.style` as
`canonicalize_css_value()` leaves it — so nothing refused a negative length, a
percentage, two values or a word that is not a width, and nothing turned a
unitless `0` into `0px`. The zeroing came first and answered `0px` to all of
it when no style was drawn, which is the right answer for none of them and
happens to be the right answer for a unitless `0`.

So the one condition, taken alone, moves the column rule from wrong to wrong for
the values the references refuse, and from right to wrong for a unitless `0`:

| `column-rule-width` | jsdom 31 | Chromium 158 | before | the condition alone | Phase 790 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `0`, no style | `0px` | `0px` | `0px` | `0` | `0px` |
| `-1px`, no style | `3px` | `3px` | `0px` | `-1px` | `3px` |
| `50%`, no style | `3px` | `3px` | `0px` | `50%` | `3px` |
| `bogus`, no style | `3px` | `3px` | `0px` | `bogus` | `3px` |
| `-1px`, `column-rule-style: solid` | `3px` | `3px` | `-1px` | `-1px` | `3px` |

The middle column was measured, on a build with `drawn_decides` changed and
nothing else: the first four rows through `el.style.columnRuleWidth` and
`getComputedStyle` on the same element, the last in a stylesheet. The "before"
and "after" columns are the engine as it stood and as it stands.

## What was done

`column-rule-width` joins the five widths that take `ValueKind::BorderWidth`,
which is the outline's grammar and the border's: three keywords, a non-negative
length, a global keyword or a function, and nothing else. The two references
refuse the same values for the column rule's width as for an outline's, and
accept the same ones, on every value this phase measured, so the rule is not a
guess at a grammar; it is the outline's, measured on the same pages.

The suite holds 30 computed values and the `el.style` answers, every one of them
the two references' own, and it was made to fail before it was believed: with
both changes taken out and the engine rebuilt it stops on its first assertion.

## What it says about the engine

- **A property nobody asked about can be the least validated one in a file.**
  `column-rule-width` was in the CSSOM's list of known properties, in the table
  of initial values (`medium`) and in `may_be_negative()`'s list of lengths
  that may not be negative — and that last entry was dead, because
  `may_be_negative()` is only read for a property that has a rule.
- **A default that answers `0px` to everything hides that.** The zeroing was
  the spec's own computed-value line, so the engine was not wrong by its own
  lights; it was the references that disagreed. A default of that kind turns
  every invalid value into one plausible answer, and a plausible answer is what
  a differential does not flag.
- **The fix for a shared branch is one line, and the fix for one property is
  two.** The condition is the task's; the rule is what makes the property
  answer what the references answer once the condition has let it through.
