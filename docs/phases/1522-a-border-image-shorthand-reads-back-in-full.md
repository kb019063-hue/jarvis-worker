# Phase 1522 — a `border-image` shorthand reads back in full

The task row
(`docs/tasks/963-a-layered-background-and-a-border-image-keep-their-text.md`)
measured two things on a style attribute; the background half was already on
main (with the page at its own address the engine composes Chromium
158.0.8127.0's exact layered absolute form — recorded in the task file
below), and the border-image half is this phase. `border-image: url(img.png)
30 round` read back `""` declared where Chromium answers `url("img.png") 30 /
1 / 0 round`; the computed value was `url("...") 30 round` where Chromium
writes `url("...") 30 / 1 / 0 round`; longhands alone computed nothing where
Chromium composes.

Measured against Chromium 158.0.8127.0 on 28 December 2026 with a 24-case
matrix on two pages (fill, one and two slice values, percentages, widths and
outsets given and defaulted, one and two repeats, gradients, `none`,
`initial`, and the invalids), the serializer has one rule per door. The
**declared** shorthand opens its slash group iff any of slice, width, outset
or repeat is not its default, and then writes everything explicit — the
default width and outset included (`30% / 1 / 0 stretch`) — and collapses to
the source alone when all four are default (`url(img.png)` reads back
`url("img.png")`). The **computed** value is always the full form, the
gradient's colours computed, and `none` when everything is default or the
value does not parse.

## What changed

The grammar — `<'border-image-source'> || <'border-image-slice'> [/
<'border-image-width'> [/ <'border-image-outset'>]] ||
<'border-image-repeat'>`, every part optional and in any order (CSS
Backgrounds 3 §5.1) — is parsed on both doors the value can enter:

1. **The cascade** (`StyleResolver::expand_shorthand`, `src/css/
   StyleResolver.cpp`): the shorthand expands to the five longhands, so
   `border-image-source` and its kin answer in the cascade for the first
   time. A CSS-wide keyword stays whole.
2. **The style attribute's table path** (`src/js/DomStyleBindings.cpp`): the
   border-image branch of the inline expander parses the same grammar and
   stores the five longhands, where before it refused everything but
   `none` — which is why the declaration vanished from `cssText`.

The two composers sit beside the tables they serve. `border_image_declared`
is `serialize_inline`'s border-image answer (the slash-group rule above);
`border_image_computed` is `put_together`'s (always full, `none` at the
defaults), reached through `parts_of("border-image")` and — for a plain
element or a CSS-wide keyword, where no longhand is in the cascade at all —
through a computed branch that reads the five longhands and takes each one's
initial where the cascade is silent. `border-image-source` computes its
gradient colours the way `background-image` computes its own
(`gradient_colors`, CSS Images 3 §3.1). Chromium refuses a width with no
slice before it, a `fill` with no slice number, and a colour as the source
(`red 30 round`); the parser refuses the same three, and `url(img.png) 30
round` after `url(img.png) 30 round` cannot come up twice — a second source,
a repeated repeat word, more than four values in a group are all refused.

## What is measured, and by what

`tests/suites/1522-a-border-image-shorthand-reads-back-in-full.cpp` holds the
matrix: eighteen declared and computed pairs on one style attribute (defaults
collapsed and open, fill, two slices, percentages, widths and outsets, two
repeats, gradients, `none`, `initial`, the three refusals), the longhands
each read beside them, `cssText` writing the composed form, the computed
value at the page's own address (`url("https://example.test/dir/img.png")`,
the base Phase 963 resolves against), and the plain element's `none`. Every
string is the engine's answer beside Chromium 158.0.8127.0's, read through
`tools/watch/chrome.sh` on the matrix pages and on the suite's own page.

Before this phase the suite fails at its first assertion (`""` against
`url("img.png") 30 / 1 / 0 round`); after it, the whole engine suite passes.

## Still open

`border-image: inherit` on an element whose parent carries a border-image
computes `none` here, where Chromium takes the parent's composed value: the
cascade has no longhands to inherit and the computed branch takes initials.
`revert-layer` on the shorthand is the same door. Both stay in the task row
with the row's remaining pieces.
