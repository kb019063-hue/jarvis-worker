# The pseudo-element names were never carried

One defect with four faces: `Selector::Parser::parse_pseudo` knew twenty
pseudo-element spellings and carried the name for three of them
(`::before`, `::after`, `::backdrop`), so everything the carried name turns
on was silent for the rest.

1. **The subject rule never fired.** `parse_complex` refuses anything after
   a compound that names a pseudo-element, but `::first-line` and friends
   named nothing, so `p::first-line span` and `::first-line:hover` parsed
   as rules that could never match. The sheet kept five selectors Chromium
   158 drops.
2. **The matcher could not answer for them.** A computed cascade for a
   pseudo-element is asked through
   `matching_specificity_for_pseudo(element, name)`, which compares the
   carried name against each selector's subject; with no carry, every rule
   that named `::marker` or `::selection` was invisible, and
   `getComputedStyle(el, "::first-line")` fell through to the element's own
   style — the row's original table.
3. **The queries threw or passed by.** The script matcher refuses an
   unknown pseudo-element name (`::foo`) and accepts a known one as a
   selector that matches no element; `::view-transition`,
   `::scroll-marker`, `::grammar-error`, `::details-content` and
   `::highlight(...)` were unknown, so the queries threw where the
   references answer nothing.
4. **The highlight was one blob.** `::highlight(` with any balanced
   argument parsed as the pseudo-class-shaped `Pseudo::Never` with no name
   carried, so two highlights shared one rule store — `::highlight(y)`'s
   rule answered `::highlight(x)` — and `::highlight(1)`, which the
   browser refuses, parsed fine.

The user-agent box and the host-bound applicability are the computed side's
own half: nothing set a `display` for the named pseudo-elements (the
engine's `block` was the element's own), and nothing stopped
`#p::placeholder` from cascading onto a `<p>` — Chromium 158 applies the
three host-bound families' rules only on the kinds they belong to.

## What measured it

The probe pages of Phase 1763, read beside Chromium 158.0.8127.0 through
`tools/watch/chrome.sh` and beside jsdom 31.0.0 through the DOM corpus's
runner (`tools/conformance/jsdom_run.mjs`): the named set through the second
argument on a `<p>` and on the four hosts, the highlight names and refusals,
the single-colon spellings, the query shapes, and the sheet's kept selectors
— each answering against the engine before and after the mends, and the two
references' splits recorded where they split.
