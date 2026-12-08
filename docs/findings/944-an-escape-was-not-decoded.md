# Finding 944 — an escape in a property name or a value was not decoded

**Severity:** a declaration the page wrote was dropped as if it had not been
written. CSS Syntax 3 §4.3.8 consumes an identifier with its escapes decoded
and §4.3.6 does the same for a string's source, so `\\63 olor: red` is the
declaration `color: red` to every implementation that reads the specification.
Here the tokeniser kept the source text: the name `\63 olor` was nobody's
property, the value `\72 ed` was nobody's keyword, and the declaration never
reached the block. Phase 847's declaration-list differential (200 pages, 5,937
graded answers) counted **124 answers** on it — 48 for the escaped property
name (`\\63 olor: red`), 40 for `color: \\72 ed`, 36 for `COLOR: \\52 ed` —
four questions per element (`cssText`, `length`, the declared value, the
computed value; the attribute question already agreed, both keeping the
source).

**Found by:** Phase 847's declaration-list differential, cause 1 of
`docs/findings/847-what-a-declaration-list-parses-to.md`. The task row
(21 of the table) named the inventory — a property name in a `style`
attribute, a value, a custom property, a selector in a rule, a declaration
written by `setProperty` — with the note that the lane measures the first two
and the others want a probe each before they are claimed. This phase ran
those probes against jsdom 31.0.0 and Chromium 158.0.0 (read 8 December
2026) and fixed every site where the references decode.

**What changed:**

- `css_consume_escape` and `css_decode_escapes`
  (`include/litebird/css/CssText.hpp`): §4.3.8's escape — hex up to six
  digits and the one whitespace that may end them, a newline after the
  backslash denoting nothing, 0 and surrogates U+FFFD — and a decode of
  every escape **outside a quoted string**, which keeps its source.
- `parse_declarations` (`src/js/DomStyleBindings.cpp`) decodes the name
  before the custom-property test and the property-name canonicalisation,
  and the value after the literal-`!important` test (an escaped `\21` is an
  identifier, not the bang) and before the empty-value rule. Every path that
  parses a declaration list goes through it: a `style` attribute, an
  attribute set from script, a `cssText` write, a rule block.
- `CssParser::parse_declaration` (`src/css/CssParser.cpp`) reads the
  property name escape-aware — the whitespace that ends the hex is part of
  the escape, not the space that ends the name — and decodes the value after
  the important test. Stylesheet rules, `@font-face` and `@keyframes`
  declarations parse here.
- `set_value` (`src/js/DomStyleBindings.cpp`) decodes the value a script
  hands `setProperty` (or a camelCase setter), blankness still the raw
  argument's own answer.
- Except a **grid** property's value, which keeps its source:
  GridGrammar reads it with its escapes intact, which is how `\31st` (the
  ident `1st`) and `1st` (a number and an ident, invalid) stay
  distinguishable — WPT's `grid-area-valid.html` takes the first,
  `grid-area-invalid.html` refuses the second, and this pull request's
  first CI run lost five subtests to flattening them into one string
  before `is_grid_property` gated the decode.

**Probes, 8 December 2026** (engine, jsdom, Chromium, same pages): a style
attribute's escaped name and value, `COLOR: \\52 ed`, a custom property
`--\\78 ` with `var(--x)` resolving, a stylesheet rule's name and value, a
`cssText` write, an attribute set from script, and a `setProperty` value all
decode in both references and now here; a `setProperty` **name**, a
`removeProperty` **name** and the setProperty value the corpus never asks
are refused as written by both references — the engine agrees and does
nothing; a selector's escape (`.f\\6f o` matching `.foo`) already worked in
all three implementations.

**What this does not fix:**

- **A string is not serialised canonically** — cause 2 of finding 847, 57
  answers still in the ledger: `content: "\\22 x"` is `content: "\"x"` to
  both references and stays source here. The decoder deliberately does not
  touch a quoted string; the suite pins the boundary.
- The token-level split of a declaration list is still a raw search for the
  first `:`: a name that spells a colon out of a literal one (`x\\: y`)
  would split at the escaped colon. No reference measurement asks for it.
- The other causes of finding 847 (vendor prefixes, functions left open,
  `calc()` order, …) are their own rows.
