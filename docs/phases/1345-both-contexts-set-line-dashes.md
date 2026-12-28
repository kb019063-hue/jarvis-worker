# Phase 1345: setLineDash on both context prototypes

## What was wrong

Contexts carried a legacy own `setLineDash` closure that captured its context:
whatever the receiver, it set that context's dash. It was constructible, had
length 0 and no name, sat on no prototype, and checked neither receiver nor
arity. Non-array iterables — Sets, typed arrays, generators, `arguments`,
strings — were silently ignored with the previous dash retained, and
Symbol/BigInt arguments and items were coerced to numbers instead of throwing.
True arrays were read through the engine's iterator loop (a replaced
`@@iterator` honoured, length taken once) instead of Blink's direct
length/index reads, and finite overflow such as `1e40` was stored as infinity.
Phase 1139 moved the getter to the prototypes and left setter sequence
conversion and finite-overflow admission open in so many words.

## What changed

Both context prototypes expose `setLineDash` as one shared receiver-checked
method (length 1, writable/enumerable/configurable, no own `prototype`, not a
constructor); association erases the legacy own closure. The brand check comes
first (`Illegal invocation`), then arity (`1 argument required, but only 0
present.`; extra arguments are ignored unconverted). The argument converts as
Blink's `sequence<unrestricted double>` converter converts it:

- a non-object throws `The provided value cannot be converted to a sequence.`;
- a true array is read directly by length and index — `@@iterator` is never
  consulted, and length is re-read for every item, so pushes, pops and
  replacements during item conversion are seen; holes read `undefined`;
- any other object goes through its `@@iterator`: nullish throws `The object
  must have a callable @@iterator property.`, a non-function throws
  `@@iterator must be a callable.`, a non-object iterator `Iterator object must
  be an object.`, a missing or non-function `next` `Expected next() function on
  iterator.`, and a non-object step `Expected iterator.next() to return an
  Object.`. `done` is read as a boolean, the `value` on the done step is
  ignored, and each item converts as it arrives. No iterator is ever closed: a
  custom `return()` is never called, on success or on failure.

Items convert by ToNumber with the number hint (`@@toPrimitive` receives
`"number"`; a nullish one falls back to `valueOf` then `toString`, skipping
non-function members). Symbol and BigInt items, primitive or wrapped, throw
`Cannot convert a Symbol value to a number` (or BigInt); a non-function
`@@toPrimitive` throws the V8-shaped `'5' returned for property
'Symbol(Symbol.toPrimitive)' of object '#<Object>' is not a function`; an
object result throws `Cannot convert object to primitive value`. Errors this
operation creates carry the `Failed to execute 'setLineDash' on '<Iface>': `
prefix and the operation realm's TypeError prototype, a traced capture, so a
saved function keeps working after its realm ends; authored exceptions
propagate unchanged. Every failure retains the previous dash.

Validation is at double level after the whole sequence converts: any
non-finite or negative value silently abandons the call, so `-5e-324` is
rejected though it would narrow to `-0`. Accepted values narrow to float with
finite overflow saturating to FLT_MAX (`3.4028234663852886e+38`) rather than
infinity; positive subnormals become 0 and `-0` is accepted and stored.
Odd-length lists duplicate and the empty list clears, as before; native dash
storage and stroking are unchanged.

There is no document-lifetime rejection: after a frame is removed, saved and
local setters on its retained HTML context still apply, including removal
during item conversion, unlike the path operations of Phases 1169 and 1318.

## Verification

Main was `d3b968a15941800e002e95336d89039bab9867fe`. Save its binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1345-both-contexts-set-line-dashes.cpp
python3 -m pip install --target build/python Pillow
PYTHONPATH=build/python python3 tests/canvas/check_1345.py --main MAIN_BINARY --candidate build/litebird
PYTHONPATH=build/python python3 tests/canvas/check_1139.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **270 readings, 192 mended, 0 LOST and 0
wrong** — every brand, arity, sequence, iterator, direct-array, overflow,
realm and lifetime reading matches. A separate navigation page checks saved
and local setters both apply after frame removal on both interfaces, with the
brand error in the frame realm's TypeError. The C++ suite tests descriptors,
brand/arity order and messages, sequence errors with sentinel retention,
authored-throw identity, iterator interleaving, direct-array reads (replaced,
null, throwing and generator `@@iterator`, subclasses, null prototypes,
mutations and accessor indices during conversion), typed arrays with their own
iterators, validation boundaries (`1e40`, `Number.MAX_VALUE` and
`3.4028236e38` saturate; negative subnormals, NaN, infinities and holes are
rejected), stored-float parity with `getLineDash`, prototype
replacement/deletion, save/restore, and GC.

Phase 1139's 143-reading page now mends 2 more with 0 LOST — `html numeric 11`
and `off numeric 11` clamp to FLT_MAX on both interfaces, the
finite-overflow admission 1139 left open — and keeps its one remaining wrong
reading unchanged (`off snapshot survives reset`: offscreen contexts still
have no `reset`). The 1154, 1169, 1251, 1258, 1272, 1282 and 1300 path pages
and the 1127, 1117 and 1108 controls are exact with 0 LOST; the 1019 metrics
page's answers are identical to main (its 184 pre-existing renderer
differences vs Chromium are unchanged). The new dash pixel page is
byte-identical to main with 32 pre-existing anti-aliasing differences vs
Chromium; `1318-native-pixels` is byte-identical (114 pre-existing) and
`1169-path-pixels` matches Chromium exactly.

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1345.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 calls across both interfaces cycling plain arrays, Sets, generators,
string items and fractional arrays, candidate measured main median 0.367514s,
byte-identical main-copy 0.353288s (-3.87%), candidate 1.040671s (+183.17%).
Median RSS was 36152 KiB for each; every checksum was 80000.

The headline is dominated by inputs main never converted: it silently ignored
Sets, typed arrays and generators with the previous dash retained, so the
candidate's interpreter-level iterator protocol there is new work, of the kind
Chromium performs. On plain arrays alone (an ad-hoc 200000-call run including
startup) candidate took 0.367s against main's 0.291s. The increase buys
receiver validation, Blink sequence conversion and double-level validation;
this is not a claim of zero overhead.

## Still open

`lineDashOffset` setter semantics, the missing offscreen `reset` (Phase
1139's one remaining wrong reading), and other context members remain open.
The [task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
