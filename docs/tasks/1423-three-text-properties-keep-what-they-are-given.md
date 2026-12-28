# Three text properties keep what they are given

**Phase 1423** ([phase](../phases/1423-three-text-properties-keep-what-they-are-given.md),
[finding](../findings/1423-three-text-properties-took-any-value.md)) gave
`text-decoration-style`, `text-underline-position` and `text-overflow` their
grammars. None was in the CSSOM's property table, so any text was a declaration:
`text-decoration-style: red`, `text-underline-position: 0` and
`text-overflow: clip ellipsis` all read back where Chromium 158 refuses them, and
`text-underline-position: left under` was kept in the order written where the
browser serializes `under left`. `CSS.supports` answered false to every value of
all three, their valid ones included.

The oracle is Chromium 158.0.0 through `tools/watch/chrome.sh`, 25 December 2026:
41 writes, the value a refused write leaves behind, a stylesheet's dropped and
kept declarations, and seven `CSS.supports` questions — the engine's answers are
byte-identical to the browser's, and the suite fails on the pre-change tree.

**Still open:**

- ~~**`CSS.supports`'s one-argument form with a bare declaration is false for
  every property**~~ **Phase 1528** reads it: CSS Conditional 3 §3 asks the
  argument to be a `<supports-condition>`, and a `<declaration>` when it is not
  one, so `CSS.supports('color: red')` now answers what
  `CSS.supports('color', 'red')` answers
  ([phase](../phases/1528-css-supports-reads-a-bare-declaration.md),
  [finding](../findings/1528-the-condition-reader-was-the-only-door.md)).
- **`text-decoration-skip-ink` is absent altogether** (row 62): Chromium keeps
  `auto`, `none` and `all` and this engine has no slot for the property, so the
  question of skipping ink round a descender is still unasked.
- The painting side of the three is untouched: `text-decoration-style`'s wave,
  `text-underline-position`'s `left`/`right` in vertical writing, and the string
  form of `text-overflow`.

## Files

`src/js/DomStyleBindings.cpp` (`ValueKind::UnderlinePosition`,
`ValueKind::TextOverflow`, `normalize_text_underline_position`,
`normalize_text_overflow`, `property_rules()`), `src/css/CssParser.cpp`
(`css_keyword_value_is_valid`, the fallback's property list),
`tests/suites/1423-three-text-properties-keep-whatever-value-they-are-handed.cpp`

## Described in

CSS Text Decoration 3 §2.3, CSS Text Decoration 4 §2.3, CSS Overflow 3 §5.1,
CSS Conditional Rules 3 ("Definition of support");

## Note

The cheapest measurement is a loop of `style.setProperty` over a list of values,
printing `value=>read` — the refusals are the empty reads, and one pass over
eighteen values found both the over-acceptance and the serialization order.
