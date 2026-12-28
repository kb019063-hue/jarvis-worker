# Invalid name escapes and custom-property priority

**Phase 1087** repairs the regressions listed in task 1023 without reverting
Phase 993's identifier decoding. Outside strings, a backslash before a line
break is a delimiter, not a continuation in a name. Declaration parsing now
rejects it for animation-name, transition-property, counter-reset and
background-image. A backslash after the keyword `none` also makes an invalid
background-image identifier, including when it consumes the space before a
stylesheet rule's closing brace. The CSSOM setter retains the existing value
when such a write is invalid. Strings and deferred `var()` / `env()` values are
not rejected by this bounded check.

Custom property declarations now recognize an escaped identifier spelling
`important` after a top-level literal bang, serializing it as `!important`.
An escaped bang, a bang in a string or block, and a second top-level bang are
not newly recognized as priority. Comments do not join identifier tokens.
The ordinary-property priority path is unchanged: applying the new extraction
there let pre-existing permissive grammars expose invalid computed values.

## Verification

`make -j2 suite SUITE=tests/suites/1087-css-escaped-priority.cpp` passes one
suite, covering the task table, stylesheet and inline declarations, CSSOM,
priority token boundaries and variable fallbacks. The same suite passes under
`make -j2 asan-suite SUITE=tests/suites/1087-css-escaped-priority.cpp`.
`make test` passes 988 suites; `make conformance` passes 1,973/1,973,
`make js-conformance` 1,154/1,158 and `make dom-conformance` 678/678.
`make url-conformance` passes 1,188/1,188, `make xml-conformance` 1,718/1,718,
and `make wpt` 9,570/9,824 with no unlisted failures. `make diff-trees`
and `make diff-xml` find zero differences against their stated references.
`make -j1 fuzz` completes with zero findings, including 400 parser and 600
XML mutations, 2,400 media cases and 5,009 CSS color inputs.

`python3 tools/computed/1087-lander-escape-probe.py` generates the original
Lander page `esc.html` and `esc.js` in the current directory. With Chromium
158 and the baseline at `96dec67b8dc26be71ccc034c4341139500c37e45`,
`tools/watch/try.sh` grades 9,650 answers: main differs in 1,995, this change
in 1,926, **69 mended, zero lost**. The task's computed and custom-property
serialization examples agree with Chromium through attribute and stylesheet.
`python3 tools/computed/1087-escape-boundaries-probe.py` generates `escape`
with 364 value variants across seven declaration doors; the same comparison
of 10,193 answers gives 612 mended, zero lost. It includes strings, URLs,
hex escapes, comments, blocks, variables, priorities and closed or EOF rules.
For either page, run the generator in a build directory, build the baseline as
`$WATCH_STATE/pm/litebird` and this head as `build/litebird`, and run
`WATCH_STATE=... TRY_LOT=... tools/watch/try.sh DIRECTORY/esc` (or `escape`).

This is not a general CSS tokenizer or complete grammar validation. Other
properties, non-custom escaped priorities, invalid variable fallbacks and
pre-existing serialization and computed-style differences remain open. The
original page still differs from Chromium on 1,926 answers; the wider page
on 3,427.
