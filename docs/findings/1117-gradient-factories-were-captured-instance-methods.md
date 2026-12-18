# Finding 1117: gradient factories were captured instance methods

ROADMAP Wave 1's Canvas 2D interface work still left createLinearGradient,
createRadialGradient and createConicGradient on individual HTML and offscreen
contexts. Libraries patching either prototype saw no operation. Borrowing a
saved factory used the captured owner, and factories did not consistently
convert required finite doubles or reject negative radial radii.

Phase 1117 installs the three shared receiver-checked operations on both
prototypes. Missing arguments and invalid receivers fail before observable
conversion; each IDL double converts and checks in order; the radial range
check follows all six conversions and happens before float narrowing. Native
factory geometry and the existing CanvasGradient payload/clone refusal remain.
Large conic angles are reduced before narrowing so finite double inputs cannot
strand the native turn-subtraction sampler. No renderer file changes.

A borrowed operation creates its result in the receiver context's relevant
realm. A traced intrinsic-prototype slot preserves that rule across prototype
mutation and ended frame realms without retaining a native Window or Realm.
The operation's errors still use its own realm. The native suite verifies
context collection with a saved method and paint, real classic/module workers,
and intrinsic clone refusal after prototype mutation.

Reproduce against main 04a9c9e:

```sh
PYTHONPATH=build/python python3 tests/canvas/check_1117.py --main MAIN --candidate build/litebird
make -j2 suite SUITE=tests/suites/1117-both-contexts-make-gradients.cpp
```

The own 929-reading Chromium page is all equal: 502 mended, zero LOST.
The preserved 752-reading Lander gradient page mends 248 with zero LOST;
its 16 remaining paint/readback faults are unchanged. Earlier gradient/pattern
controls lose nothing. The actual PNG is all 480000 pixels exact, with 4800
mended, zero LOST and unchanged old instance-door bands. The native suite
fails before the change and passes afterwards. Full commands, raw-log paths,
measured creation/lookup tradeoffs and acceptance state are in
[Phase 1117](../phases/1117-both-contexts-make-gradients.md).

**Still open:** other canvas/context/Path2D/worker interface members, general
state/mirror/setter semantics, matrix precision, pattern sources/taint and
gradient sampling/no-stop/degenerate behavior. This closes only the gradient
factory slice, not the parent task.
