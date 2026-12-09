# 1001. A 2D context had no canvas

A library handed only a context could not obtain its size or export/copy its
bitmap: `ctx.canvas` was undefined even though the canvas's cached context
worked. Both HTML and offscreen bindings lacked the reverse association and
the context interface prototype.

Phase 1001 adds a readonly prototype getter backed by a branded, traced owner
slot, preserving exact wrapper identity and lifetime. Existing opaque HTML
reset/restore self captures are made collector-visible so the reverse edge
does not pin unreachable canvases. See the [phase](../phases/1001-a-2d-context-answers-for-its-canvas.md)
for implementation, reproducible native and independent browser/PNG checks,
and remaining scope. Native red/green and canonical focused ASan/UBSan pass;
independent Chromium script answers improve 17/134 to 134/134 and real PNG
samples 0/108 to 108/108, with zero lost matches and full candidate/browser
image equality. Initial normal runs pass 932 suites; after refreshing main,
935 suites and 114 cross-origin checks pass. Strict same-main pixels are
unchanged on all 119 regression pages. Broad conformance checks and focused
sanitizers pass before and after that refresh; initial exclusive fuzz passes
and its refreshed repeat is in progress. Isolated main/copy/candidate costs
show no meaningful cached-drawing regression.
