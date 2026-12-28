# Phase 888 — an empty custom property is a value

## What was wrong

`style="--x: "` read back as no declaration at all: `cssText` `""`,
`length` `0`. jsdom 31.0.0 and Chromium 158.0.0 both answer
`--x: ;` and `1` — CSS Variables 1 §2 allows any token sequence as a
custom property's value, *including none*, and the empty value is exactly
what `--x: ;` writes. It was twenty answers of Phase 847's declaration
differential, cause 7, on ten of the corpus's 200 cases — the `cssText` and
`length` of each. The same text written through `e.style.cssText` dropped
the same way, and a `<style>` rule's `--x: ;` never reached `rule.cssText`
either.

Two gates held it out, and both looked at the value before they looked at
the name:

1. **The declaration splitter** (`parse_declarations` in
   `src/js/DomStyleBindings.cpp`) pushed a parsed declaration only when
   `!declaration.value.empty()` — right for every real property, where an
   empty value is invalid, and wrong for a custom one.
2. **`normalize_value`** answered `false` to an empty value on line two,
   before the `is_custom_property` branch three lines below could take it.
   Every path into a block — a style attribute, a `cssText` write, a
   sheet's rule through `StyleState::load` — goes through these two.

`CssParser::parse_declaration`, the row's originally named file, already
returned `--x` with an empty value and its caller already pushed it
(`css_keyword_value_is_valid` says yes to any value of a property it does
not know, and `--x` is not in its table): the sheet half was lost later,
at the same `normalize_value` gate, when the rule's
`CSSStyleDeclaration` loaded the declaration into its block.

## What was done

The splitter now pushes a declaration with an empty value when the name is
a custom property, and `normalize_value` takes the custom branch *before*
the empty check — an empty value is the value for `--x`, and still
invalidates everything else. Nothing else moved: the cssText writer already
wrote `name + ": " + value + ";"`, so an entry whose value is empty comes
out `--x: ;` with the space, which is the references' text; and
`setProperty('--x', '')` still *removes*, because CSSOM §6.2.1 says the
empty string invokes `removeProperty` (jsdom's own implementation at
`CSSStyleDeclaration-impl.js` does exactly that, and Chromium agrees).

## What was measured

All three implementations, through the declaration differential's own
runners (`run_engine`, `run_jsdom`, `run_chromium`), plus direct probes of
the paths the lane does not grade:

| question | jsdom 31 | Chromium 158 | engine after |
| :--- | :--- | :--- | :--- |
| `style="--x: "` → `cssText` | `--x: ;` | `--x: ;` | `--x: ;` |
| … → `length` | `1` | `1` | `1` |
| … → `getPropertyValue('--x')` | `' '` (see below) | `''` | `''` |
| … → computed `--x` | `' '` (see below) | `''` | `''` |
| `<style>#d { --x: ; color: red }` → `cssRules[0].cssText` | `#d { --x: ; color: red; }` | the same | the same |
| `cssText = '--x: '` round trip | `--x: ;`, `1`, attr `--x: ;` | the same | the same |
| `setProperty('--x', '')` | removes, `length` 0 | removes, `length` 0 | removes, `length` 0 |
| `--x:7px;--y:8px` (control) | `--x: 7px; --y: 8px;` | the same | the same |
| `--X: 7px` (control) | `--X: 7px;`, `1` | the same | the same |
| `color: ` (control) | dropped, `0` | dropped, `0` | dropped, `0` |

**The one shape to know:** jsdom's raw `getPropertyValue('--x')` for the
empty value is a single space — its implementation returns `" "` when the
stored value serialises empty and its parser marks the node omitted — while
Chromium answers the empty string. The lane strips each answer's line
before comparing (`parse_output` rstrips), so all three read alike there
and the questions are graded; the spec's serialisation of an empty token
sequence is the empty string, which is what Chromium and this engine answer
raw. The suite pins the raw empty string and says why in its header.

## Verification

- `tests/suites/888-an-empty-custom-property-is-a-value.cpp`: the five
  answers above for the attribute, the sheet, the `cssText` write and the
  `setProperty` removal, and the three controls — every expected value read
  from both references through the lane's runners.
- `./build/test_suite`: **857/857** suites.
- `make diff-declarations`: **412 → 392 disagreements**, the twenty stale
  lines deleted from `declaration-ledger.txt`, no new disagreement, ledger
  exact.
- `make diff-style-api`, `make diff-computed`, `make diff-rules`: exact,
  unchanged (25, 47, 908).
- `check_numbers`, `check_docs`, `check_suites`, `security-worker`,
  `dom-conformance`: green.

## What is left, and what it is not

This closes one of Phase 847's eight causes. Beside it on the same ledger
are the escapes, the string serialisation, the vendor prefix, the
shorthands, `!important`'s sibling rows, and `calc()` term order — each
its own row. `@supports (--x: )` still answers false
(`supports_declaration` refuses an empty value before it reads the `--`
prefix): no lane grades an `@supports` condition on an empty custom
property, so it was left alone rather than claimed without a measurement.
