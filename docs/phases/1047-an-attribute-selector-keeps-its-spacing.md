# Phase 1047 — an attribute selector's spacing in CSSStyleRule text

Row "An attribute selector keeps its source quotes" (task 853) has two parts:
the quotes, done by Phase 891, and the rest of the selector's text. Phase 891
left general serialisation open. This phase takes the spacing part.

## What was wrong

`selectorText` and `cssText` copied the selector as written, except for the
value's quotes. So `[ data-x = '1' ]` read back `[ data-x = "1" ]`, `[ data-x ]`
kept its inner spaces, and `[data-x="1"  I]` kept the double space before the
flag. CSSOM serialises the parsed selector, so none of those spaces survive.

## Change

`serialize_selector_attribute_values` (`src/dom/Selector.cpp`) now writes each
recognised attribute selector from its parts:

- `[`, then the name as written (a namespace prefix included), then the matcher as
  written, then the value as a double-quoted string, then ` i` or ` s` after one
  space if there is a flag, then `]`;
- a presence test is `[` the name `]`, so `[ data-x ]` is `[data-x]`.

The flag is written in lower case. The selector used by matching is not changed.
Selectors that do not parse are copied as before, and a bracket in a string, a
comment or an escape is still not an attribute selector.

## Measurement

Against the engine before and after, on the cases in the suite:

| written | before | after |
|---|---|---|
| `[ data-x = '1' ]` | `[ data-x = "1" ]` | `[data-x="1"]` |
| `[ data-x ]` | `[ data-x ]` | `[data-x]` |
| `[data-x="1"  I]` | `[data-x="1"  I]` | `[data-x="1" i]` |

After the change, matching is what it was: the `[ data-x = '1' ]` rule styles the
matching element, `p[ data-x = '2' i ]` matches case-insensitively, and the
`:not([ data-x ])` rule styles the element without the attribute. Those three
are checked in the suite.

The reference browsers are not installed in this sandbox, so the target here is
CSSOM's rule (serialise the parsed selector) and not a Chromium or jsdom
measurement. A differential run against both is the check to make when they are
available.

## What it measures

`tests/suites/1047-an-attribute-selector-keeps-its-spacing.cpp`, one `TEST`. It
fails without the change (signal 6, at the first serialisation) and passes with
it.

## What is still open

The row keeps its other parts, listed in task 853: attribute name case (the
engine keeps the case written, which CSSOM also does, so it is not a known
divergence), comments within an attribute selector, the newline pass, and
namespace resolution. General selector canonicalisation is not done.
