# 1037. Gradients were plain objects with captured methods

DOM gradient factories returned plain objects. `CanvasGradient` was absent,
`addColorStop` was an own closure, borrowing the method still changed the
original paint, and invalid offsets/colours or missing arguments were not
rejected. This made interface inspection and borrowed-method libraries fail.

Phase 1037 gives DOM HTML/offscreen linear, radial and conic gradients their
realm's nonconstructible interface, a shared branded prototype method and
its required argument/error checks. Native paint payloads, style identity,
save/restore and the renderer remain intact. Worker globals and `self`
expose the interface too.

See the [phase](../phases/1037-canvas-gradients-have-their-interface.md) for
commands and acceptance evidence. Main is genuinely red on interface
exposure. The original narrow trial missed four clone regressions: once the
own function moved to the prototype, a gradient became an empty cloneable
object. Lander returned head `11e10d57`. Repaired source `291831f5` gives each
gradient intrinsic host state, so both existing serializer walks refuse it
with `DataCloneError`, regardless of own properties or prototype mutation.
There is no artificial uncloneable expando and no clone-core change.

The exact returned page reproduces four LOST on `11e10d57`, and **358 mended,
zero LOST across 752 answers** with the repair. Lander's new 1734-answer clone
page also holds: **218 mended, zero LOST**, independently repeated here.
The expanded own page has **253 mended, zero LOST across 505 answers**; actual
PNG samples still mend 162, zero LOST. All 48 interpolated-pixel differences
and three offscreen restored-style reads stay unchanged; the latter are
visibly red and separately queued.

After resolving a documents-only integration conflict, source `643a4ed6`
includes main `879df67` and retains the same clone repair. All three browser
trials pass again with the same zero-LOST results. Fresh canonical own
ASan/UBSan, **955 native suites + 114 cross-origin checks**, twelve broad gates,
strict 119-page pixels and seven exclusive fuzz lanes all pass again. Native
regression tests include real classic/module-worker clone/post refusals and
transfer atomicity. Integrated costs show 2.43% creation overhead and 8.37%
slower repeated method lookup, with equal RSS medians (34256 KiB). This is an
interface fix, not a speedup. Every other part of the wider canvas-interface
task stays open.
