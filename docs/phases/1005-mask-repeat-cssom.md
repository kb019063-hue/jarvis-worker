# Phase 1005 — `mask-repeat` in the CSSOM

The style object treated `maskRepeat` as an expando rather than a CSS
property; `setProperty('mask-repeat', ...)` was refused and computed reads
were empty. The landing session measured 49 of 49 questions differing from
Chromium. A declared invalid value was not rejected by the expando.

`mask-repeat` is now a known non-inherited property with initial `repeat`.
It uses the background `<repeat-style>` grammar: the six single keywords,
two axis keywords, and comma-separated layers; malformed entries are refused.
Declarations fold equal axes and the two repeat/no-repeat pairs, normalize
whitespace and commas, and preserve a previous declaration on invalid writes.
Computed lists are repeated or truncated to the number of mask images, including
when an explicit `inherit` first takes the parent's computed list. This is
CSSOM and computed-style work, not a change to mask painting.

## Verification

* `make -j2 suite SUITE=tests/suites/1005-mask-repeat.cpp`: one suite passes
  with initial, stylesheet, camel-case and dashed writes, invalid writes,
  serialization, CSS-wide values and inherited and cyclic layer lists.
* `python3 tools/conformance/compare_with_jsdom.py tests/computed/1005-shared-mask-repeat.html tests/computed/1005-shared-mask-repeat.js`:
  114/437 lines matched before, 437/437 after. With a fresh main binary at
  `$WATCH_STATE/pm/litebird`, run
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/1005-watch TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/computed/1005-shared-mask-repeat`:
  Chromium disagreements 323 to 0, none lost.
* The broader `1005-mask-repeat` page is 497 lines: Chromium 365 to 6
  disagreements, 359 healed, none lost; jsdom 132/497 to 477/497. Its six
  browser disagreements are three unresolved custom-property substitutions
  and three mask-image gradient serializations, both pre-existing independent
  gaps. jsdom disagrees with Chromium about matching repeat lists to image
  counts, so those cases are excluded from the shared probe.
* `1005-mask-cascade` adds 68 Chromium questions about stylesheet, invalid
  writes, inheritance and differing image counts: 68 to 1 disagreements,
  none lost. The remaining question is a `mask` shorthand reset.
  `1005-mask-isolation` asks 196 mask/background interactions: 63 to 14,
  none lost; the 14 left concern background declaration serialization.
  Run either through the same `try.sh` command with its page name.
* `1005-mask-matrix` checks 392 pair/whitespace and two-image list answers
  across valid and invalid keywords: 280 Chromium differences before, zero
  after, zero lost.
* `make -j2 asan-suite SUITE=tests/suites/1005-mask-repeat.cpp` passes.
  `make test` passes 939 engine suites; tree construction 1973/1973,
  DOM conformance 678/678, URL 1188/1188, XML 1718/1718, JS 1154/1158
  (its existing floor), and WPT 9570/9824 (254 listed failures). Tree/XML
  differential and fuzz pass. The six CSSOM differential ledgers remain exact:
  computed 13, style API 7, declarations 7, values 200, rules 0, refusals 0.
* `1005-mask-shorthand` separately asks 32 shorthand interactions; all 32
  remain different from Chromium, none lost. The separate
  [mask shorthand task](../tasks/1005-mask-shorthand-does-not-set-its-longhands.md)
  records that existing gap; this phase does not claim to decompose `mask`.

General `var()` resolution remains an engine-wide task, and neither full
`mask-image` grammar and normalization nor mask painting are implemented by
this phase.
