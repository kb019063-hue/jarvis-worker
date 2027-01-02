# Phase 1789 — a `counters()` naming no counter gives its box a line

**Phase 1789, [finding 1789](../findings/1789-a-counters-naming-no-counter-gave-no-text.md).**
The first still-open bullet of
[the generated-box row](../tasks/990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md)
(host `docs/tasks/990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md`):
a `counters()` that names no counter in scope evaluated to nothing, so
its generated box laid out no text and read `300px`/`0px` where
Chromium 158.0.0.0 gives the line, `300px`/`12px`. CSS Lists and
Counters 3's rule for a counter that is not in scope — behave as
though it had been reset to 0 — is the one `counter()` already
followed here; `counters()` (which joins the in-scope values of one
name, outermost first) now renders that same nonexistent-counter
value, formatted in the style asked, when there is none to join.

This restores Phase 1655's mend, which landed in the lot of
30 December 2026 and went back with it whole when the lot was
reverted (`3cd387b45`, for an unrelated sanitizer failure): its
ordered-scope evaluation comes back only in the part this bullet
needs, because the kept-empty-text half of that phase is already on
`main` through Phase 1751.

## What was wrong

Measured on `main` `63c47ebac` against Chromium 158.0.0.0
(`tools/watch/chrome.sh`), 300px hosts in `font: 16px/12px monospace`
(here-before is the engine on that base):

| case | Chromium 158 | here before |
| :--- | :--- | :--- |
| block `counters(cup, ".")`, no such counter | host 12px, `300px`/`12px` | host 0px, `300px`/`0px` |
| block `counter(cup)` (control) | host 12px, `300px`/`12px` | the same |
| block `""` (control) | host 0px, `300px`/`0px` | the same |
| block `counters(cup, ".", upper-alpha)` | `300px`/`12px` | `300px`/`0px` |
| block `counters(cup, ".", none)` | `300px`/`0px` | `300px`/`0px` |
| inline `counters(cup, ".")`, empty host | host 12px, `auto`/`auto` | host 0px |
| `::after` block `counters(cup, ".")` | `300px`/`12px` | `300px`/`0px` |
| inline-block `counters(cup, ".")` | 1 glyph wide, `12px` | 0px wide, `0px` |
| inline-block `counters(cup, ".") "x"` | 2 glyphs | 1 glyph |

`eval_counters_function` in `src/css/StyleResolver.cpp` returned the
empty string when the named counter was absent (or its stack empty),
where `eval_counter_function` beside it rendered the value 0 in the
asked style. Three measurements pin that the browser lays out a
value, and not an empty run with a line: an inline-block box of the
list is one glyph wide in Chromium (9.64062px at 16px monospace,
10.1875px in serif) — identical to its `counter(cup)` and to a
literal `"0"` in both faces, where `""` measures 0px; beside an
`"x"` it measures two glyphs, before the `x` and after it; and
under the `none` style it measures nothing, as the value 0 styled
as `none` does. The neighbouring empty evaluations agree already
and stay agreeing: `attr()` of a missing attribute, a lone
`close-quote` at depth 0 (Phase 1751), and `no-open-quote` alone all
take no line in both engines, so the line here is the rendered
value's, not a property of empty generated boxes in general.

## What changed

- `src/css/StyleResolver.cpp` (`eval_counters_function`): over no
  in-scope counter of the name — absent from the scope map the
  layout hands down, or present with an empty stack — `counters()`
  now returns `format_counter_value(0, style)`, the
  nonexistent-counter value in the style asked, as `counter()`
  does. With no scope at all (style resolution, which has no
  counters to look in) it still evaluates to nothing, as before:
  only the layout's evaluation renders a value, and there a scope
  (possibly empty) is always handed down. Nothing else changes:
  the layout already keeps the evaluated text even when empty
  (Phase 1751), and the used-size reader already reads it back, so
  the block, inline and `::after` forms take their line and their
  `300px`/`12px` (or `auto`/`auto`, inline) with no reader or
  layout change.

Suite `tests/suites/1789-a-counters-naming-no-counter-gives-its-box-a-line.cpp`
pins the 14 Chromium rows above (inline-block widths in glyphs, over
a one-glyph reference, so no font metric is copied into the
expectations); the engine and Chromium 158 agree on every row of
the suite page. Neighbours 364, 385, 930, 1045, 1249 and 1751 pass
alone. Battery on this head, measured 1 January 2027: conformance
1973/1973, dom 678/678, js 1203/1203, url 1188/1188, xml 1718/1718,
WPT 20315/20837 with 0 failing unlisted, render-conformance passing
(45016 canvas checks), diff-trees 0 differ (4×1500) and diff-xml 0
DIFFER with 3000/3000 round trips. The full unit run reached 1294
passes in one process before the sandbox abort at the
web-browser-server suite, which passes alone (the documented
sandbox server class); the sanitizer lane is CI's and was not run
here.

Still open on the row, unchanged: a list holding a `url()` or an
alternative text is not answered for, a list that is not a content
list (`"a" var(--x) "b"` with `--x: mid`) is painted here and
generates no box in Chromium, and the computed `content` of a list
with a `var()` in it is still not read.
