# Phase 1424: globalAlpha on both context prototypes

## What was wrong

Each context carried its own `globalAlpha` accessor from the renderer's
bridge, capturing its context, with none on either prototype. Its setter
coerced through a plain number switch: objects read as 0 without calling
`valueOf`, a Symbol silently became 0, a BigInt was accepted numerically,
authored conversion exceptions were swallowed, and `undefined` stored 0.
Storage was float, so `0.1` read back `0.10000000149011612` and `5e-324`
read back `0`. Phases 1359 and 1401 left "`globalAlpha` semantics" open in
so many words; `direction` and `font` keep the same placement.

## What changed

Both context prototypes expose one shared receiver-checked `globalAlpha`
accessor pair (`get globalAlpha`, length 0; `set globalAlpha`, length 1;
enumerable and configurable; no own `prototype`; neither is a constructor);
association erases the legacy own accessor. The brand check comes first for
both halves: a bad or cross-interface receiver throws `Illegal invocation`
before any conversion is attempted. The setter converts its value as an
unrestricted double — the Phase 1345 item conversion with this property's
prefix, `Failed to set the 'globalAlpha' property on '<Iface>': `:
ToNumber with the number hint, Symbol and BigInt (primitive or wrapped) a
TypeError, a non-function `@@toPrimitive` the V8-shaped message, an object
result `Cannot convert object to primitive value`. Authored exceptions
propagate unchanged, and every failure retains the previous alpha.

A non-finite result — NaN, either infinity, or `undefined` — is then
ignored, as is any result outside [0, 1] (`2`, `-1`, `1.0000000000000002`,
`-5e-324`): the previous alpha is retained in each case. An accepted value
is stored as a double (native state, saved state and per-pixel metadata all
moved from float to double), so readback is exact: `0.1` reads `0.1`,
`5e-324` is preserved, and `-0` is accepted with its sign. An assignment
equal to the current alpha is skipped entirely, as in Blink: `-0` over `0`
(or `0` over `-0`) retains the previous sign, since `-0 == 0`. Painting clamps
the stored double to float exactly as before, so raster output for
previously-valid assignments is unchanged. Errors carry the operation
realm's traced TypeError prototype, so a saved accessor keeps working after
its realm ends; and there is no document-lifetime rejection — a removed
frame's retained contexts still take an alpha, like `lineDashOffset`. The
renderer's standalone bridge keeps its own accessor, erased at association
as before.

## Verification

Main was `9176dc21145d4bf6c49979c5d7cd5cb17c2eb330`. Save its binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1424-both-contexts-global-alpha.cpp
python3 -m pip install --target build/python Pillow lxml
PYTHONPATH=build/python python3 tests/canvas/check_1424.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **164 readings, 96 mended, 0 LOST and 0
wrong** — every shape, brand, conversion, message, realm, storage and
lifetime reading matches. A separate navigation page checks saved and local
setters both apply after frame removal on both interfaces. The C++ suite
tests the descriptor and function shapes, brand checks on both halves with
zero conversions attempted, the conversion table against a retained
sentinel, exact error messages and realms, authored exception identity, the
number hint, non-finite and out-of-range retention, exact double readback
parity with the native state (including `-0`'s signbit), prototype
shadowing/deletion/replacement with saved accessors still operating,
save/restore, resize and `reset` clearing, foreign-realm receivers, a
removed frame, and GC.

Predecessors in the same trial: Phase 1401's 78-reading `reset` page, Phase
1359's 153-reading `lineDashOffset` page, Phase 1345's 270-reading
`setLineDash` page and the 1251/1258/1272/1282/1300/1154/1169 path pages
are exact or unchanged with 0 LOST; the 1019 metrics page's answers are
identical to main. The new alpha pixel page is exact against Chromium
(0 browser differences; 30720 pixels mended vs main), and the historic pixel
pages (`1401-canvas-reset-pixels`, `1359-line-dash-offset-pixels`,
`1345-set-line-dash-pixels`, `1318-native-pixels`, `1169-path-pixels`) are
pixel-identical to main.

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1424.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 assignment cycles across both interfaces (plain numbers, numeric
strings, `valueOf` objects, Symbols caught, out-of-range values and
`0.1`s), candidate measured main median 0.654397s, byte-identical main-copy
0.627999s (-4.03%), candidate 2.212488s (+238.10%). Median RSS was 37608 KiB
for each; every checksum was 80000.

The headline is dominated by work main did not do: it never called
`valueOf` and never threw for a Symbol, so the candidate's conversion
callbacks and exception construction there are new work of the kind Chromium
performs. The increase buys receiver validation, Blink conversion and exact
double storage; this is not a claim of zero overhead.

## Still open

`direction` and `font` keep their own legacy accessors with the same
conversion defects (probed during Phase 1401, deliberately unchanged);
`save`/`restore` prototype placement and other context members remain open.
The
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
