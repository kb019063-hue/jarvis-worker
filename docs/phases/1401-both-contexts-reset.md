# Phase 1401: reset on both context prototypes

## What was wrong

`reset()` existed only on HTML contexts, and there only as an own property
installed per context at `getContext("2d")` time, capturing the context in a
closure. Offscreen contexts had no `reset` at all: calling it threw
`reset is not a function`, and `OffscreenCanvasRenderingContext2D.prototype`
carried no `reset`. The HTML placement was also off-spec: Chromium exposes
`reset` as a writable, enumerable, configurable prototype method (length 0,
no arguments, undefined return) on **both** interfaces, brand-checking the
actual receiver.

## What changed

Both context prototypes now expose one shared receiver-checked `reset`
method (length 0, name `reset`, writable/enumerable/configurable, no own
`prototype`; it replaces the HTML-only own installed closure, whose legacy
own property is erased at association like the other migrated members). The
method brand-checks the actual receiver: a foreign or cross-interface
receiver throws the operation realm's `Illegal invocation` TypeError before
anything runs. On a valid receiver it calls the native
`CanvasRenderingContext2D::reset()`, which clears the bitmap to transparent
black, clears the path, clip and transform, discards the state stack (a
later `restore()` is a no-op), and restores every drawing-state field to its
default — the exact Chromium semantics, verified pixel-for-pixel. Errors
carry the operation realm's traced TypeError prototype, so a saved method
keeps working (and keeps producing correct-realm errors) after its realm
ends; a retained removed-frame context still resets, like the other migrated
members. There is no per-context native capture, so nothing here can leak a
native Realm.

## Verification

Main was `16932b77fd80e24d33b573676df960ad64065e9a` (Merge PR #1383). Save
its binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1401-both-contexts-reset.cpp
python3 -m pip install --target build/python Pillow lxml
PYTHONPATH=build/python python3 tests/canvas/check_1401.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **78 readings, 43 mended, 0 LOST and 0
wrong** — descriptor shapes on both prototypes, brand checks (including
cross-interface receivers), full state-clearing, bitmap clearing, stack
discard, undefined return, prototype shadowing/deletion with saved methods
still operating, foreign realms, removal retention, and GC all match. The
pixel page (dirty-then-reset on both interfaces) is exact against Chromium
(0 browser differences; 3416 pixels mended vs main), and a navigation page
checks saved and local methods both apply after frame removal on both
interfaces. The C++ suite additionally covers brand checks with zero state
change on failure, saved-method operation after shadowing and deletion, and
collector safety across the descriptor lifetime.

Predecessors in the same trial: Phase 1359's 153-reading `lineDashOffset`
page, Phase 1345's 270-reading `setLineDash` page, and the
1251/1258/1272/1282/1300/1154/1169 path pages are exact or unchanged with
0 LOST; Phase 1139's dash page now matches Chromium exactly — its long-open
`off snapshot survives reset` reading is mended by this phase (1 mended,
0 wrong) — and the 1019 metrics page's answers are identical to main
(its 184 wrong readings pre-date this phase). The historic pixel pages
(`1359-line-dash-offset-pixels`, `1345-set-line-dash-pixels`,
`1318-native-pixels`, `1169-path-pixels`) are pixel-identical to main.

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1401.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 dirty-then-reset cycles across both interfaces (guarded so the
main binary, which lacks offscreen `reset`, completes the same loop —
on main the offscreen half therefore does no reset work), candidate
measured main median 5.228935s, byte-identical main-copy 5.209546s
(-0.37%), candidate 5.955645s (+13.90%). Median RSS was 37228 KiB for each;
every checksum was 80000.

The increase buys receiver validation plus the offscreen reset work main
never performed; the HTML half's native cost is unchanged. This is not a
claim of zero overhead.

## Still open

`globalAlpha`, `direction` and `font` keep their legacy own accessors with
the same conversion defects (probed during this phase, deliberately
unchanged: `globalAlpha` is float32 on main but double in Chromium, accepts
Symbol/BigInt silently, and never calls object conversions); `save`/
`restore` prototype placement and other context members remain open. The
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
