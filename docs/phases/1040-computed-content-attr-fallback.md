# Phase 1040 — string fallbacks for computed content attr()

After Phase 1036, `content: attr(title, "fallback")` was still answered as
the expression instead of the title or fallback on elements and their
`::before`/`::after` pseudo-elements. Chromium 158 and jsdom 31 resolve the
attribute; an empty attribute is present and wins over the fallback.

The bounded computed-content string reader now accepts a comma followed by
one or more CSS string tokens as a plain `attr()` fallback. It finds the end
of the function without mistaking commas or parentheses inside strings for
syntax, decodes CSS escapes, combines adjacent strings, and substitutes the
fallback only if the attribute is absent. It preserves the specified value.
Simple ASCII names are accepted in either case; HTML names are folded at
lookup and foreign-element names are looked up exactly as received. The
existing declaration storage can already lowercase names before this lookup,
so uppercase SVG names remain incorrect, not fixed by this phase.

## Verification

* `make -j2 suite SUITE=tests/suites/1040-computed-content-attr-fallback.cpp`:
  one suite passes for present, missing and empty attributes, CSS escapes,
  multiple fallback strings, quoted delimiters, mutation and pseudo-elements.
* With an `origin/main` binary at `$WATCH_STATE/pm/litebird`, run
  `WATCH_STATE=/tmp/1040-watch WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/computed/1040-content-attr`:
  273 lines, Chromium 158 disagreements 199 to 113, 86 mended and none lost.
  `1040-content-names` asks 32 lines: 18 to 4, 14 mended and none lost.
  `1040-content-combinations` asks 324 lines: 178 to 80, 98 mended and none
  lost. `1040-content-mutation` asks 28 lines: 20 to 0, none lost. Earlier
  `1036-content-matrix` asks 336 lines: 18 to 0, none lost.
* `python3 tools/conformance/compare_with_jsdom.py tests/computed/1040-content-attr.html tests/computed/1040-content-attr.js`:
  jsdom 31 agrees on 74/273 before and 156/273 after. Pseudo-element style
  is not supported by jsdom, so its answers are not a browser oracle for it.

## Still open

Typed `attr()`, non-string fallbacks, nested functions, escaped identifiers,
uppercase names in SVG, mixed counter/URL values and alternative text are not
handled here. The rest of the task, including declaration validation, URL
serialization and replacement-element inheritance, remains open.
