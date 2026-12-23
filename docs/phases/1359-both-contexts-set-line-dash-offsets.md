# Phase 1359: lineDashOffset on both context prototypes

## What was wrong

Each context carried its own `lineDashOffset` accessor from the renderer's
bridge, capturing its context, with no accessor on either prototype. The
setter coerced through the engine's plain number switch: objects read as 0
without ever calling `valueOf`, a Symbol silently became 0, a BigInt was
accepted as its numeric value, and an authored conversion exception was
swallowed. Finite overflow was stored as infinity, so `1e40` read back
`Infinity`. Phase 1345 left "`lineDashOffset` semantics" open in so many
words.

## What changed

Both context prototypes expose one shared receiver-checked accessor pair
(`get lineDashOffset`, length 0; `set lineDashOffset`, length 1; enumerable
and configurable; no own `prototype`; neither is a constructor); association
erases the legacy own accessor. The brand check comes first for both halves:
a bad receiver throws `Illegal invocation` before any conversion is attempted.
The setter converts its value as an unrestricted double — the Phase 1345 item
conversion with this property's prefix, `Failed to set the 'lineDashOffset'
property on '<Iface>': `: ToNumber with the number hint, Symbol and BigInt
(primitive or wrapped) a TypeError, a non-function `@@toPrimitive` the V8-shaped
message, an object result `Cannot convert object to primitive value`. Authored
exceptions propagate unchanged, and every failure retains the previous offset.

A non-finite result — NaN, either infinity, or `undefined` — is then ignored,
again retaining the previous offset. A finite result narrows to float
saturating at FLT_MAX, as Blink's conversion does: `1e40` reads back
`3.4028234663852886e+38`, `-1e40` its negative, `0.1` reads back the float
`0.10000000149011612`, positive subnormals become 0, and `-0` is accepted and
stored. The getter returns the stored float as a double. Errors carry the
operation realm's traced TypeError prototype, so a saved accessor keeps
working after its realm ends; and there is no document-lifetime rejection —
a removed frame's retained contexts still take an offset, like `setLineDash`.
Native storage, save/restore and stroking are unchanged; the renderer's
standalone bridge keeps its own accessor, erased at association as before.

## Verification

Main was `3b150c4f84dcb1f6f4d08ac4165cf3e1a985fc92`. Save its binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1359-both-contexts-set-line-dash-offsets.cpp
python3 -m pip install --target build/python Pillow
PYTHONPATH=build/python python3 tests/canvas/check_1359.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **153 readings, 82 mended, 0 LOST and 0
wrong** — every shape, brand, conversion, message, realm, storage and lifetime
reading matches. A separate navigation page checks saved and local accessors
both apply after frame removal on both interfaces, with the conversion error
in the frame realm. The C++ suite tests the descriptor and function shapes,
brand checks on both halves with zero conversions attempted, the conversion
table against a retained sentinel, exact error messages and realms, authored
exception identity, the number hint, non-finite retention, float saturation
and readback parity with the native state (including `-0`'s signbit),
prototype shadowing/deletion/replacement with saved accessors still operating,
save/restore, resize clearing, HTML `reset`, foreign-realm receivers, a
removed frame, and GC.

Predecessors in the same trial: Phase 1345's 270-reading `setLineDash` page
and the 1251/1258/1272/1282/1300/1154/1169 path pages are exact with 0 LOST;
Phase 1139's dash page keeps its one remaining wrong reading
(`off snapshot survives reset` — offscreen `reset` is still missing, a
separate member) with its two `numeric 11` readings already mended by 1345;
the 1127/1117/1108 controls are unchanged and the 1019 metrics page's answers
are identical to main. The new offset pixel page is byte-identical to main
with 40 pre-existing anti-aliasing differences vs Chromium; the 1345 dash
page is byte-identical (32 pre-existing), `1318-native-pixels` is
byte-identical (114 pre-existing) and `1169-path-pixels` matches Chromium
exactly.

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1359.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 assignments across both interfaces cycling numbers, numeric
strings, `valueOf` objects, Symbols (caught) and NaNs, candidate measured
main median 0.223791s, byte-identical main-copy 0.230524s (+3.01%),
candidate 0.595086s (+165.91%). Median RSS was 36236 KiB for each; every
checksum was 80000.

The headline is dominated by work main did not do: it never called
`valueOf` and never threw for a Symbol, so the candidate's conversion
callbacks and exception construction there are new work of the kind Chromium
performs. On plain numbers alone (an ad-hoc 200000 set-and-read run including
startup) candidate took 0.306s against main's 0.227s. The increase buys
receiver validation and Blink conversion; this is not a claim of zero
overhead.

## Still open

`globalAlpha`, `direction` and `font` keep their own legacy accessors with the
same conversion defects (probed during this phase, deliberately unchanged);
offscreen `reset` is still missing although Chromium exposes it on the
prototype; `save`/`restore` prototype placement and other context members
remain open. The
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
