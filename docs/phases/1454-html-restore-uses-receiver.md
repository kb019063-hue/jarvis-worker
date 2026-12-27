# Phase 1454: HTML canvas restore uses the actual receiver

## What was wrong

The HTML 2D context installed `save`/`restore` and its four drawing-state
attributes as per-context closures and own properties. A borrowed method could
therefore restore the construction context instead of its receiver, and an
invalid receiver could still touch that context. Own mirror properties also
shadowed prototype descriptors, while the restore synchronizer wrote through
script properties and could rewrite restored native paint or erase an author
shadow.

Phase 1054 had already repaired ordinary-owner paint and shadow handling. This
phase repairs the remaining HTML receiver and live-property paths without
changing the offscreen binding.

## What changed

HTML `save`, `restore`, `fillStyle`, `strokeStyle`, `lineWidth` and
`globalCompositeOperation` now come from the shared interface prototype. The
methods validate the actual receiver and never capture its construction
context. The native drawing-state stack remains the only stack. Four internal
readback slots preserve the legacy values, and restore/reset/resize refresh
them from native state without calling a script setter or changing an own or
authored prototype property.

The canvas state assignment helper is shared with the existing non-HTML fast
path. HTML assignments selected through the prototype accessor update native
state and the hidden readback value, not an own JavaScript property. Explicit
own data properties, accessors, non-writable properties and authored prototype
descriptors retain ordinary JavaScript behavior. The old Phase 1054 lifetime
assertion was updated to the same contract already used by the shared offscreen
methods: retaining a prototype method does not retain its construction
context, and an unbound call throws `TypeError`.

## Verification

`make -j2 all` and the focused native suites for Phases 1043, 1054 and 1454
pass. The new `1454-html-restore-uses-receiver` suite covers shared method
identity, borrowed and invalid receivers, own/prototype descriptors and
collection of both construction contexts.

The independent Phase 1054 comparison passes with **905 script answers: main
713/905, candidate 839/905, 126 mended, zero LOST**. Its 800×600 PNG comparison
has **480000/480000 correct pixels in both binaries, zero LOST**, and the
native-paint/neighbour crop remains byte-identical to main. The pixel scorer
now permits parity because the claim-base binary already contains Phase 1054's
pixel repair; it still requires zero LOST.

The new `tests/canvas/1454-html-shadow-edges` control reaches its end marker
and answers **103/103 Chromium questions: main 54/103, candidate 103/103, 49
mended, zero LOST**. The aligned receiver page has **169 lines, 14 mended and
zero LOST** over the claim-base engine; its remaining differences are the
already-known own-key and seal/freeze/prevent predicate cases. The independent
prototype/paint and deletion probes each have zero differences from Chromium.
The exact-head ordinary gates also pass: **1251 native suites plus 114
cross-origin checks**; HTML **1973/1973**, DOM **678/678**, URL **1188/1188**,
XML **1718/1718**; JS **1202/1203** with the existing `iteration.dat` failure
and **90/90** everyday cases; WPT **11513/11770** with **257 listed failures
and zero unlisted failures**. The four 1500-page corrected tree differentials
have zero differences. The XML differential has zero differing documents and
3000/3000 round trips. The seven-lane fuzz run has zero findings. The focused
Phase 1454 ASan/UBSan suite passes with `make -j1 asan-suite`; the initial
`-j2` attempt was killed by compiler OOM before running tests. Render
comparisons are **94 + 41 pages, zero differences/errors**, and the jsdom owner
control is **80/80 identical on both binaries**.

Reproduce the focused checks with:

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1454-html-restore-uses-receiver.cpp
make -j2 suite SUITE=tests/suites/1054-html-restore-keeps-paint-and-shadows.cpp
make -j2 suite SUITE=tests/suites/1043-offscreen-restores-its-paint.cpp
PYTHONPATH="$PWD/build/1054-python-deps" python3 tests/canvas/check_1054.py \
  --main build/1054-main --candidate build/litebird
```

The shadow-edge browser/main/candidate comparison is reproduced with
`tools/watch/try.sh` on `tests/canvas/1454-html-shadow-edges`, using
`build/1054-main` as the claim-base binary. Logs from this run are in
`/tmp/morrow-head-check1054.out` and `/tmp/morrow-head-shadow-{main,chrome}.out`.

## Still open

This is a bounded receiver/live-property repair, not completion of every Canvas
2D readback issue. General colour serialization (including named colours,
alpha precision and wide-gamut/OKLCH forms), the remaining own-key and
seal/freeze/prevent predicate differences, and other context interface members
remain open. Offscreen behavior is intentionally unchanged. The ordinary
conformance and focused sanitizer runs above are complete; full `deep`, `asan`
and `asan-unit` remain CI-only and were not run in this sandbox.
