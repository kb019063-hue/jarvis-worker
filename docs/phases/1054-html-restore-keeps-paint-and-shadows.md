# Phase 1054: ordinary HTML restore keeps paint and author shadows

## What was wrong

The HTML wrapper synchronized script mirrors by calling the property setters
again, after native restoration. `Color::to_hex()` dropped alpha, and reparsing
that string replaced the actual restored native paint. Even an empty restore
made half-transparent red opaque. For object paints the wrapper deleted an own
property without distinguishing an engine mirror from an explicit author
shadow. Data properties and accessors could disappear or setters could run.
The first native alpha assertion genuinely failed baseline `dfa8f4d` (128
expected, 255 actual), then passed the repaired source.

## What changed, and the rejected wider cut

Ordinary-owner HTML restore now updates only ordinary engine-owned mirror
cells directly. It never calls a setter and does not reparse native paint.
Colours serialize alpha; gradient/pattern mirrors are removed to expose the
existing live native read. A four-bit exotic observer marks explicit own
property definitions; those shadows, accessors and explicitly deleted slots
are not synchronized. The native stack already owns and traces saved paints;
no redundant saved-state stack or opaque owning pointer was added.

The first cut also corrected actual-receiver dispatch. Four older independent
pages showed zero LOST, but a deliberately hostile prototype-getter plus
invalid-receiver page found **two LOST**. Main's wrong bound receiver erased a
mirror, accidentally exposing the browser-correct prototype value. Throwing
correctly without a complete live-property interface lost that answer.

The accepted cut therefore repairs only calls on their original HTML owner
without authored prototype state properties. Foreign receivers or authored
prototype state properties delegate to the original wrapper, with its bugs
unchanged. `save()` is unchanged; offscreen code is unchanged. The committed
four-line `1054-prototype-controls` page preserves the rejected cut's exact
adversary. `1054-html-receivers` is the earlier independent receiver/property
page adapted to HTML contexts without dropping questions. No general
getter/setter or interface work is smuggled into this paint fix.

## Browser, baseline and candidate

Baseline binary: `dfa8f4d92816d1cc9579258b0ee960b052a52f14`; candidate engine
and suite source: `1bf1454`. Reference: HeadlessChrome 158.0.8127.0.
`build/1054-pixels.log` records the independent script and actual PNG trial:

| Trial | Main right | Candidate right | Mended | LOST |
| --- | ---: | ---: | ---: | ---: |
| Own script answers | 537/905 | 701/905 | 164 | 0 |
| Whole 800×600 PNG pixels | 463616/480000 | 480000/480000 | 16384 | 0 |

The PNG is one independently rendered page, not thousands of independent
cases. It includes native translucent fill/stroke, empty restore, own
shadow/accessor readback, native object paint under shadows and opaque
neighbour controls. All pixels are compared with zero tolerance. The last
two rows remain byte-identical to main and Chromium.

Reproduce (build `build/1054-main` from the named baseline before this patch):

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1054-html-restore-keeps-paint-and-shadows.cpp
# Push before the canonical focused sanitizer invocation.
make -j2 asan-suite SUITE=tests/suites/1054-html-restore-keeps-paint-and-shadows.cpp
python3 -m pip install --target build/1054-python-deps Pillow==12.0.0 lxml
PYTHONPATH=build/1054-python-deps python3 tests/canvas/check_1054.py --main build/1054-main --candidate build/litebird
```

The native suite covers translucent fill and stroke, all three gradient
factories, pattern identity and pixels, explicit own data/accessor descriptors,
setter nonreentrancy, deletions, four mirror properties, nested/empty/capped
stacks, same-size resize/reset, saved-only JS-paint GC retention and the
existing bound-method owner lifetime/release. Ordinary foreign-receiver and
prototype cases are checked against browser/main/candidate, not blessed as
correct native expectations.

## Broader acceptance and costs

Pending while this PR remains draft: canonical focused sanitizer, full native
run, eight broad gates, old gradient/interface controls, surrounding jsdom
controls, strict surrounding PNG comparisons, exclusive fuzz, isolated
main/copy/candidate nine-round costs and ready-head CI. No success is claimed
for a pending check.

## Still open

This is a bounded improvement, **not closure of the task**. Foreign/borrowed
HTML save/restore semantics, authored prototype state properties and the
context interface/live-property shape remain open; the retained legacy paths
can still erase shadows or rewrite alpha. Ordinary colour mirrors, invalid
setter behavior, wide-gamut serialization, reset/resize preservation of own
author shadows, interpolation and broader Canvas 2D completion remain open.
The existing separate offscreen colour task is unchanged. No rendering
algorithm improvement or speedup is claimed.
