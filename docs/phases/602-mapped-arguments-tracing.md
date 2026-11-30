# Phase 602: mapped arguments keep a scope without making it immortal

A sloppy function with simple parameters can create a mapped arguments exotic.
It owns its call environment; that environment binds the arguments object. The
collector did not see this strong edge, so its owner-count test treated the
scope as externally rooted and every otherwise-dead cycle survived. Direct
`eval` also enables arguments and exposed the same cycle (Phase 586).

The exotic counts its one environment reference when it is solely owned by its
object, and marks the environment when reached. A shared exotic is deliberately
conservative: another native owner or a second object is treated as an external
root, since counting once per object would overcount the single shared pointer.
Thus an unreachable cycle with a shared exotic can remain until its extra owner
is released; collecting every such shared cycle is not claimed here.

The standalone unit suite checks escape, closure aliasing, mutation and deletion,
a native exotic owner, and flat dead-call residue. Deleting counting, marking,
or the sole-owner guard separately makes that suite fail. Three stress cases
also agree with Node under forced collection. Before the fix, 10 to 100 calls
left 90 additional cells for direct eval and explicit arguments, and 270 for a
closure cycle. Afterwards each is zero at 200 and 2,000 calls; the complete GC
residue corpus is flat in 25/25 cases, and GC stress agrees in 31/31 cases
(three seeds, interval 8). Node agrees on the three stress expectations.

Local checks: all 628 unit suites; tree construction 1973/1973; JS 1153/1158;
DOM 678/678; URL 1188/1188; XML 1718/1718; WPT 9570/9824 with no unexpected
failures; tree and XML differentials; deep pages 1332/1332. These existing
conformance gaps are not changed by this work. Full sanitizer and fuzz results
are reported on the PR; CI remains required before landing.

Fuzz passed, including the ASan-built browser. `make -j1 asan` did not
complete locally: after 30 minutes it was still compiling the full unit
harness, so it was stopped. Full sanitizer suites are required on CI; this
local timeout is not a sanitizer pass.
