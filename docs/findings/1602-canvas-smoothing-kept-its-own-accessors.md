# Finding 1602: canvas smoothing kept its own accessors

## Wrong

Both 2D context wrappers carried their own `imageSmoothingEnabled` and
`imageSmoothingQuality` accessors from `Canvas2D.cpp`, with neither on its
prototype. Those accessors captured the context; borrowing a getter or setter
with another receiver could read or write the original context, and a bad
receiver did not throw. The quality setter's plain `to_string` missed
`@@toPrimitive("string")`, ignored authored conversion failures and did not
throw for a Symbol. Removing an HTML context's document left its old values
visible instead of resetting them. The native sampling itself was already
correct for the controls measured here.

## Change

[Phase 1602](../phases/1602-both-contexts-canvas-smoothing.md) installs two
shared accessor pairs per interface, removes the renderer bridge's own
properties at association and checks the actual receiver first. Boolean
conversion is ToBoolean without calling object hooks; quality is DOMString
conversion with a string hint and exact `low`/`medium`/`high` matching.
The existing native state remains authoritative. The HTML lifetime observer
uses its existing weak canvas owner to reset only these fields once at
disposal; setters still operate afterward, and offscreen is independent.

## Evidence

`TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh tests/computed/1602-canvas-smoothing`
prints **262 lines; main 164 different, fixed 0; 164 mended, LOST 0** against
Chromium 158, including after merging main `387468c`. The native suite
`tests/suites/1602-both-contexts-canvas-smoothing.cpp`
passes; it checks receiver brands, exact conversion and errors, native
fields, state, prototype mutation, realm identity and HTML disposal. The
same suite also passes under AddressSanitizer and UndefinedBehaviorSanitizer.
The full `make -j2 test` passes 1,372 suites and 114 cross-origin checks after
merging main, zero failures; the neighboring line-style suite also passes.
HTML/JS/DOM/URL/XML conformance and WPT also pass their recorded floors
(WPT 19,729/20,800, 1,071 listed and zero unlisted). `make diff-trees
diff-xml` reports zero differences; `make fuzz` reports zero findings. The cost fixture
separates equivalent primitive work (+13.27%)
from the added conversion work (+568.97%, including previously missing
Symbol throws), with a byte-identical baseline control within 2.05% and RSS
equal at 40,324 KiB on the final refactor.

## Still open

Other context members and sampling gaps remain in the canvas-interface task;
this finding does not claim a general reset of an HTML context at disposal.
