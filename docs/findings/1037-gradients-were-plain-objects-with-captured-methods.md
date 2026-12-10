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
exposure. Source `248233b5` mends 247 script answers and 162 actual PNG samples,
zero LOST; 48 interpolated-pixel differences and three offscreen restored-style
reads remain unchanged. The latter are visibly red and separately queued.
Canonical own ASan/UBSan, 952 native suites + 114 cross-origin checks, twelve
broad gates, strict 119-page pixels and seven exclusive fuzz lanes passed.
Isolated creation cost is within control noise; repeated method lookup is
5.99% slower, with equal RSS medians. This is an interface fix, not a speedup.
Every other part of the wider canvas-interface task stays open.
