# An escape in a property name or a value is not decoded

**An escape in a property name or a value is not decoded** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md),
[finding](docs/findings/847-what-a-declaration-list-parses-to.md)), **Done in Phase 944**
([phase](docs/phases/944-escapes-decode-before-the-name-is-looked-up.md),
[finding](docs/findings/944-an-escape-was-not-decoded.md)): CSS Syntax 3 §4.3.8
consumes an identifier with its escapes decoded, and neither declaration tokeniser
did — `\\63 olor: red` was the declaration `color: red` to jsdom 31 and Chromium
158 and nothing here, `color: \\72 ed` was `color: red` to them and nothing here,
and so was `COLOR: \\52 ed`. Phase 847's declaration-list differential counted
**124 answers** of this shape — 48 for the escaped property name, 40 and 36 for
the two escaped values — and the ledger carried them until this phase; it now
reads **257 disagreements**, those 124 gone.

Phase 944 decoded both halves where a declaration list is parsed and where a
script hands a value to a setter, and probed the rest of the row's inventory
before claiming any of it:

- a property name in a `style` attribute — fixed (`parse_declarations`,
  `src/js/DomStyleBindings.cpp`); the lane measured it.
- a value (`\\72 ed`, `COLOR: \\52 ed`) — fixed, same function; the lane
  measured it.
- a custom property (`--\\78 `) — fixed by the same name decode; both
  references answer `--x: 7px` and `var(--x)` resolves; probed.
- a selector in a rule — **already decoded** here (`.f\\6f o` matched
  `.foo` in all three implementations before this phase); probed, no work.
- a declaration written by `setProperty` — the **value** decodes (both
  references set `red` from `\\72 ed`; fixed in `set_value`), the **name**
  does not (both references refuse `\\63 olor` as written; probed, no work),
  and `removeProperty`'s name is refused the same way (probed, no work).
- a stylesheet rule (`<style>#a { \\63 olor: red }`) — fixed
  (`CssParser::parse_declaration`, `src/css/CssParser.cpp`); both references
  colour the element, probed.
- a `cssText` write and an attribute set from script — fixed by the same
  `parse_declarations`; both references decode, probed.

A quoted string keeps its source (`content: "\\22 x"` stays as written): what
a decoded string becomes when it is serialised is cause 2 of finding 847, a
different row, and the suite pins the boundary.

## Files

`include/litebird/css/CssText.hpp` (the decoder, `css_consume_escape` and
`css_decode_escapes`), `src/js/DomStyleBindings.cpp` (`parse_declarations`,
`set_value`), `src/css/CssParser.cpp` (`parse_declaration`),
`tests/computed/declaration-ledger.txt` (381 → 257, written by
`make diff-declarations-write`), `tests/suites/944-an-escape-in-a-property-name-or-a-value-is-not-decoded.cpp`

## Described in

CSS Syntax 3 §4.3.6 (consume a string token), §4.3.8 (ident-like tokens),
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 1)

## Note

The 124 answers were the cheapest block in the ledger to move: one element's
`cssText`, `length`, declared value and computed value disagree together, and
all four agreed the moment the name and value were decoded before anything
looked them up.
