# Resolved logical insets of a positioned box

**Phase 1099** completes the logical-inset portion left by Phase 994. That
phase made `getComputedStyle` answer the used physical inset lengths of an
out-of-flow box, but its logical names could still read `auto`. The same four
stored sides now answer `inset-inline-start/end` and `inset-block-start/end`,
mapped using the element's computed writing mode and direction. The two logical
shorthands serialize those resolved sides as one or two values.

The new path uses exactly the physical path's guard: it does not invent a
layout for an in-flow, disconnected, hidden or generated box, or a box whose
current cascade no longer matches an out-of-flow layout. In those cases the
existing computed-value path remains in place. The physical inset answers,
layout, and CSSOM declarations are unchanged. This does not repair unrelated
inaccuracies in the stored physical lengths; when they are wrong the logical
spellings inherit the same limitation.

## Verification

`make -j2 suite SUITE=tests/suites/1099-resolved-logical-insets.cpp` passes a
suite for physical and logical declarations, opposed insets, directions,
vertical and sideways modes, shorthands, in-flow and hidden controls. The same
suite passes under `make -j2 asan-suite SUITE=tests/suites/1099-resolved-logical-insets.cpp`.
`make test` passes 998 suites. The conformance targets pass their floors:
HTML 1,973/1,973, JS 1,154/1,158, DOM 678/678, URL 1,188/1,188 and XML
1,718/1,718; WPT is 9,570/9,824 with no unlisted failures. `make diff-trees`
and `make diff-xml` find no differences against their stated references.
`make -j1 fuzz` finishes with zero findings, including 400 parser mutations,
600 XML mutations, 2,400 media cases and 5,009 CSS color inputs.

`python3 tools/computed/1099-logical-insets-probe.py` generates `insets.html`
and `insets.js` in the current directory; against Chromium 158 and baseline
`5da8354b26d32841f2b7458f0f2d93a952253b87`, `tools/watch/try.sh` grades
5,281 answers: main differs in 1,804, this phase in 1,032, **772 mended and
zero lost**. The 440 cases span five writing modes, both directions, absolute,
fixed, relative and static positioning, physical and logical declarations,
percentages, shorthands, the inline declaration text and box sizes.

`python3 tools/computed/1099-logical-insets-neighbours.py` generates the
`neighbours` page: 960 combinations include a differently oriented parent,
normal, hidden, ancestor-hidden, display-contents, detached, pseudo-element,
relative and fixed cases. On the same baseline its 12,481 answers show **780
mended, zero lost**; 1,811 still differ from Chromium. Run either generator in a
build directory, put the baseline binary at `$WATCH_STATE/pm/litebird`, build
this head as `build/litebird`, and run `WATCH_STATE=... TRY_LOT=...
tools/watch/try.sh DIRECTORY/insets` (or `neighbours`). The browser comparison
is by individual answer, not by a group of answers.
