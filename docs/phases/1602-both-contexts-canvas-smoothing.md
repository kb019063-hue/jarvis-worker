# Phase 1602: canvas smoothing on both context prototypes

## What was wrong

`CanvasRenderingContext2D` and `OffscreenCanvasRenderingContext2D` exposed
`imageSmoothingEnabled` and `imageSmoothingQuality` as own accessors supplied
by the renderer bridge. They captured the context that created them and were
absent from both prototypes. Borrowed accessors therefore operated on that
captured context instead of throwing for a bad or cross-interface receiver.
The quality setter used plain `to_string`: it ignored `@@toPrimitive` with a
string hint, swallowed conversion failures and silently ignored a Symbol
instead of throwing Chromium's prefixed TypeError. The two native fields
already had correct ordinary state and sampling behavior. The untouched HTML
fields also stayed at their previous values after document disposal, where
Chromium resets them to `true` and `"low"`.

## What changed

`src/js/DomHtmlBindings.cpp` puts enumerable/configurable accessor pairs for
both names on each interface's prototype and erases the renderer bridge's own
accessors when a DOM context is associated. Each half checks the actual
receiver and interface before doing anything. Getter and setter functions
have lengths 0 and 1, their WebIDL names, no own `prototype`, and cannot be
constructed. The setter's `undefined` (including no argument) is false for
the boolean and ignored for the enum. The boolean uses ToBoolean without
calling object conversion hooks, so `Symbol()` is true. Quality converts as
a DOMString (string hint, `toString` then `valueOf`), retains its previous
value for unknown strings and propagates authored conversion exceptions. Its
TypeErrors have Chromium's property/interface prefix and the operation's
realm. The native bool/string remain authoritative and keep their existing
save/restore, reset, resize and sampling behavior.

The HTML context lifetime observer already knows when its current document
is discarded. It uses its existing weak canvas owner to reach the native
context and resets only these two fields once at that point; it does not
retain the context or change other members. Later setters still work,
offscreen is independent, and conversion that discards the frame can set the
converted value afterward. Adopting a canvas out of a document before
disposal preserves its state.

## Verification

The independent 262-reading page `tests/computed/1602-canvas-smoothing.{html,js}`
was run against Chromium 158, a saved baseline at `786f5e2`, the merged
main baseline `387468c` and the fixed binary; both baselines produced the same
result. It covers both interfaces, descriptors and sharing, invalid and
cross-interface receivers before conversion, conversion order and exact
errors, native state and `drawImage` controls, shadow/replacement/deletion,
foreign-realm errors, and HTML/offscreen lifetime behavior:

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1602-both-contexts-canvas-smoothing.cpp
make -j2 asan-suite SUITE=tests/suites/1602-both-contexts-canvas-smoothing.cpp
# Save main's binary as $WATCH_STATE/pm/litebird (or /tmp/watch/pm/litebird).
TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh tests/computed/1602-canvas-smoothing
```

The trial prints **262 lines; main 164 different, fixed 0; 164 mended, LOST
0**. The native suite passes both interfaces, direct native field checks,
conversion errors and realm checks, GC, removal and conversion-triggered
removal; it also passes under AddressSanitizer and UndefinedBehaviorSanitizer
with leak detection disabled as prescribed by `make asan-suite`. The
renderer bridge remains for standalone callers; no renderer
code, image filter or sampling algorithm changed. The dedicated page's
`drawImage` control reports identical 1:1 pixels and distinct smoothed versus
nearest 8×8 output on both interfaces. After merging main and the neighboring
line-style change, `make -j2 test` passes **1,372 engine suites and 114
cross-origin checks, 0 failures**; its monolithic run finished in 363 seconds.
Both standalone canvas suites (smoothing and line style) pass. `make conformance
js-conformance dom-conformance url-conformance xml-conformance wpt` passes HTML
1,973/1,973, JS 1,202/1,203 (the existing iteration failure), DOM 678/678,
URL 1,188/1,188, XML 1,718/1,718 (261 canonical forms; 2,585 documents), and
WPT 19,729/20,800 in 507 files (1,071 listed failures, zero unlisted).
`make diff-trees diff-xml` reports 0 differences across all four 1,500-page
parse5 modes, 0 XML differences in 4,000 documents and 3,000/3,000 XML
round trips. `make fuzz` completes with 0 findings across parser, pipeline,
XML, media, colour, Brotli and network mutation controls.

## Cost

Run alone, with a saved baseline and a byte-identical copy beside the
candidate:

```sh
python3 tests/canvas/cost_1602.py --main MAIN_BINARY --candidate build/litebird
```

On source commit `fc1e3f9`, one warmup then 11 interleaved runs measured
160,000 primitive assignment/read iterations and 80,000 conversion cycles
across both interfaces, against baseline `786f5e2` and its byte-identical copy.
The median milliseconds were:

| workload | main | main copy | candidate | candidate vs main |
| --- | ---: | ---: | ---: | ---: |
| primitive assignment/read | 310.816 | 304.460 | 352.053 | +13.27% |
| conversion, including `@@toPrimitive` and caught Symbol throws | 238.274 | 238.283 | 1593.979 | +568.97% |

Median RSS was 40,324 KiB for all three. The primitive lane includes property
lookup, brand checks and native reads; the conversion lane includes work the
old setter did not do (the exotic hook and a TypeError on each Symbol), so
it is not equivalent-work overhead. The checksums were 160000 and 80000 for
all binaries.

## Still open

Other context interface members, general image/pattern sampling, and the
untouched lifetime state of unrelated canvas members remain open in the
[canvas-interface task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md).
This phase does not claim a general canvas-document reset.
