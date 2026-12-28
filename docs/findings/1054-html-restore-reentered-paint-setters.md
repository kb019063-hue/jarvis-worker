# Finding 1054: HTML restore reentered the paint setters

## What was wrong

The HTML drawing-state wrapper called `set_property` after native `restore()`.
For a colour it serialized `Color::to_hex()`, then the setter parsed that
opaque string back into the native paint. Even an empty restore changed
`rgba(255, 0, 0, 0.5)` from alpha 128 to 255. For gradients and patterns the
wrapper erased the own property indiscriminately, including explicit author
data properties and accessors. Native drawing could be right while script
readback was wrong; checking only one was insufficient.

## What changed

Phase 1054 synchronizes ordinary engine-owned HTML mirrors directly, without
calling JS setters or parsing a restored paint. Noncolour mirrors are removed
so the existing native live read returns the original gradient/pattern object.
A four-bit exotic observer distinguishes explicit own definitions from engine
mirrors, including descriptors with otherwise ordinary attributes. Explicit
own definitions and deleted slots are left alone. Native state remains the
only drawing-state stack; no second JS stack or native root was added.

This is deliberately bounded to calls on the method's original HTML owner
without authored prototype state properties. Foreign receivers and authored
prototype state properties use the unchanged legacy wrapper. A first wider
receiver-checking implementation lost two answers main had right by
coincidence: a prototype getter returned the browser-correct black after an
invalid borrowed call erased main's stale mirror. The committed
`tests/canvas/1054-prototype-controls.{html,js}` preserves that rejection.
Changing receiver checks alone was not safe. No general canvas getter/setter
or offscreen implementation changes are included.

## Verification

The native suite genuinely failed baseline's empty-restore alpha assertion
(128 expected, 255 actual), then passed the repaired source. It also covers
fill/stroke translucent readback, all three gradient factories, pattern
identity and pixels, author descriptors and setter nonreentrancy, deletion,
nested/empty/capped stacks, same-size resize/reset, saved-only GC retention
and the existing bound-method lifetime.

On source `1bf1454` against baseline `dfa8f4d`, independent Chromium script
answers are **537/905 main, 701/905 candidate; 164 mended, zero LOST**.
One actual 800×600 PNG is **463616/480000 main, 480000/480000 candidate**:
16384 pixels mended, zero LOST. The opaque native-paint and neighbour rows
remain byte-identical to main. These are pixels of one page, not 16384
independent tests. Reproduce with:

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1054-html-restore-keeps-paint-and-shadows.cpp
# Push before the focused sanitizer command, as required by AGENTS.md.
make -j2 asan-suite SUITE=tests/suites/1054-html-restore-keeps-paint-and-shadows.cpp
python3 -m pip install --target build/1054-python-deps Pillow==12.0.0 lxml
PYTHONPATH=build/1054-python-deps python3 tests/canvas/check_1054.py --main build/1054-main --candidate build/litebird
```

See the [phase](../phases/1054-html-restore-keeps-paint-and-shadows.md) for the
surrounding controls, broader gates and measured costs.

## Still open

The task is **not closed**. Foreign/borrowed HTML save/restore receiver
semantics, authored prototype properties and general context interface shape
remain wrong. Those legacy paths can still corrupt alpha or erase author
shadows. Ordinary colour readback, invalid setter semantics, reset/resize
preservation of author shadows and wide-gamut serialization also remain
outside this bounded restore repair. Offscreen ordinary colour mirrors remain
a separate task. The remaining browser differences are recorded, not changed
into expected success or excused by a tolerance.
