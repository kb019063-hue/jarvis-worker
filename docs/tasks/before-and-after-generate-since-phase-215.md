# `::before` and `::after` generate since Phase 215

**`::before` and `::after` generate since Phase 215** (`docs/phases/215-the-icon-that-had-no-box.md`, finding 219): a string-valued `content` makes an inline run — an ordinary `TextBox` with no node, so `textContent` is untouched — appended before the children (`::before`) or after them (`::after`). Measured on the row's own oracle: the Rust Book's icon-only anchor was `800x0` with an empty inline box and is now `800x20` with a line and a text box, and `#a::before{content:"XXX"}` grows the line 30.2 → 63.1.

**Phase 364** (`docs/phases/364-generated-content-keeps-a-list-and-reads-the-attribute.md`, finding 364) made `content` a list (`"a" "b"` → `"ab"`), added `attr(name [,fallback])` (with `var()`), `open-quote`/`close-quote`, and made unknown functions a skipped item rather than a poison pill.

**Phase 385** (`docs/phases/385-counters-in-generated-content.md`, finding 385) added `counter()`/`counters()` with `counter-reset`/`counter-increment`/`counter-set` and named counter styles (`decimal`, `lower-roman`, `upper-alpha`, etc.) scoped per CSS Lists 3.

**Still open:** `url()` in `content` still generates nothing (no replaced element); `::first-line`, `::first-letter`, `::marker`, `::placeholder` and `::selection` match no box; the glyph itself is not drawn when the fallback font has no such codepoint (U+F105 measures the 9.6px the font can draw), which is why the box existing is the claim and not the picture; `list-style-type` outside `content` and implicit HTML `<ol>` numbering remain separate

## Files

`src/css/CssParser.cpp`, `src/css/StyleResolver.cpp`, plus layout and paint for the generated box (`src/layout/`, `src/render/`)

## Described in

holdout-01 re-run 2026-11-23 (`tools/real_pages/holdout-01/README.md`)

## Note

The row that un-blocks icon-font-only controls — a large fraction of real-world buttons, links and menu items. Glyph-level correctness (the actual glyph) matters less than the box existing and being hit-testable
