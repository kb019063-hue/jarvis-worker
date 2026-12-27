# Phase 1423 — three text properties keep what they are given

Three text properties were missing from the CSSOM's grammar table, and a
property the table does not name falls through to `canonicalize_css_value`,
which keeps whatever it is handed:

- `text-decoration-style` (CSS Text Decoration 3 §2.3) — `solid`, `double`,
  `dotted`, `dashed`, `wavy`;
- `text-underline-position` (CSS Text Decoration 4 §2.3) — `auto`, `from-font`,
  or `under` beside at most one of `left` and `right`, in either order;
- `text-overflow` (CSS Overflow 3 §5.1) — `clip`, `ellipsis` or one string.

So `text-decoration-style: red`, `text-underline-position: 0` and
`text-overflow: clip ellipsis` were declarations here and are not in Chromium
158; `text-underline-position: left under` was kept in the order the page wrote
it, where the browser serializes `under left`; and the same three properties
were answered **false** by `CSS.supports` for *every* value, their valid ones
included, because the fallback list of properties a condition may name could not
validate them either.

## What changed

- `value_rules` in `src/js/DomStyleBindings.cpp`: `text-decoration-style` is a
  keyword of the shared table, and `text-underline-position` and `text-overflow`
  get two grammars of their own (`ValueKind::UnderlinePosition`,
  `ValueKind::TextOverflow`) with the serializers
  `normalize_text_underline_position` and `normalize_text_overflow` — the second
  keeps a string's case and its quotes, which is why it reads the value as
  written and not its lowercased copy.
- `src/css/CssParser.cpp`: the keyword table gains the five decoration styles;
  `css_keyword_value_is_valid` gains the two grammars the table cannot hold (the
  order-insensitive `under left` / `left under`, and the one-value
  `text-overflow`); and the fallback list of properties a `@supports` condition
  may name gains the three names.

## The mend

The first cut of the two grammars in `css_keyword_value_is_valid` read them
**ahead of** the guards every other property goes through, so a `var()` and the
CSS-wide keywords were refused for these two properties: a rule holding
`text-underline-position: inherit` or `text-overflow: var(--o)` lost the
declaration. Virel's trial of head `dcf59cc` caught it — `LOST 7 of 72`, with
`mended 25` — and named both the guards and a second fault: the pair of words
was compared as one string, so `under   left`, with two spaces, was no value.
Both are mended here: the two properties are read after the CSS-wide keyword and
`var()` guards, and the words are compared after `collapse_unquoted_space`.

## The second mend

Virel's second trial (27 December) found the other half of the grammar: CSS Text
Decoration 4 §2.3 writes `auto | [ [ under | from-font ] || [ left | right ] ]`,
and `from-font` combines with `left`/`right` exactly as `under` does —
`from-font left` reads back as `from-font left`, and `CSS.supports` holds for both
orders. The first cut had read the pair as `under` alone, so those eight lines
were refused. The serializer and the parser's check now take one word of each
group in either order, and `under from-font`, `left right` and `from-font
from-font` stay refused, as the browser refuses them.

## What is measured, and by what

`tests/suites/1423-three-text-properties-keep-whatever-value-they-are-handed.cpp`
holds the reference's answers to 41 writes (10 for the style, 18 for the
position, 13 for the overflow), the value a refused write leaves behind, a
stylesheet whose three bad declarations are dropped and whose three good ones are
kept, and seven `CSS.supports` questions. Every expected string is Chromium
158.0.0's, read through `tools/watch/chrome.sh` on 25 December 2026 — the
engine's own output for the same page is byte-identical. The suite fails on the
pre-change tree at its first assertion.

The suite's last section is the trial's own page: a `<style>` whose seven rules
hold a `var()`, `inherit`, `initial`, `revert`/`unset`, `under   left` and three
invalid values, the `cssRules` text of each, the computed values, an `@supports`
condition and three `CSS.supports` questions — Chromium 158.0.0's answer, line
for line.

`make -j2 test` 1238/1238, `make render-conformance` 90/90 and 41/41 pages with
canvas toDataURL 45016/45016, `make reference-diff` 36 pages / 321 boxes / 0
disagreeing, `check_docs`, `check_suites` and `check_numbers` clean.

## Still open

- **`CSS.supports('color: red')` in its one-argument form is false for every
  property, valid ones included** — `CSS.supports('color', 'red')` and
  `CSS.supports('(color: red)')` are both true here and in Chromium, and the
  bare declaration form is refused by the condition reader before any grammar
  sees it. That is a `CSS.supports` question, not a text one, and it is its own
  row.
- The three properties now refuse what the browser refuses and serialize as it
  does; what they *do* — the wave of `text-decoration-style`,
  `text-underline-position`'s `left`/`right` in vertical writing, and
  `text-overflow`'s ellipsis beside its string form — is unchanged by this
  phase, and `text-decoration-skip-ink`, which is still absent altogether, is
  row 62's.
