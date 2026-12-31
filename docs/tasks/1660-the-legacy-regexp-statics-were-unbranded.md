# The legacy RegExp statics were unbranded, with setters everywhere

**The getters answered any receiver and every name carried an inert
setter.** Annex B's legacy statics (`$1`–`$9`, `input`/`$_`,
`lastMatch`/`$&`, `lastParen`/`$+`, `` leftContext/`$` ``,
`rightContext`/`$'`) were installed unbranded — a getter called on a
plain object, a subclass constructor or another realm's `%RegExp%`
answered with the stored string instead of throwing TypeError — and
with setters on all nineteen names, where the spec gives the
seventeen span names no setter at all. `RegExp.prototype.compile`
likewise accepted subclass and cross-realm instances. 25 test262
files under `annexB/built-ins/RegExp/` measured it (23
`legacy-accessors` files, 2 `compile` files), 29 December 2026 at the
pinned commit `2e58f87d8350` (`annexB` stood at 60 failures of 1,086;
the graded set, which does not include `annexB`, stood at 15,669 of
15,686 and stands there still).

Fixed in Phase 1660 by branding every accessor with
GetLegacyRegExpStaticProperty's SameValue(%RegExp%, this) check —
resolved capturelessly from the callee's realm — removing the setters
the spec leaves undefined (only `input`/`$_` keep theirs, now branded
too), and making `compile` require the receiver's [[Prototype]] to be
this realm's %RegExp.prototype%. This reverses Phase 1077's documented
decision to match Node v22.22.3, which answers these files the old way
and fails them there; suite 1077's Node-diff probe was updated to the
new answers. `annexB` now stands at 35 failures (finding 1660).
[phase](../phases/1660-the-legacy-regexp-statics-are-branded.md),
[finding](../findings/1660-the-pinned-tests-outrank-node.md).

## Files

`src/js/BuiltinsRegExp.cpp` (the branding, the getter-only shapes, the
compile gate, the accessor names),
`tests/suites/1660-legacy-regexp-statics-are-branded-and-mostly-getter-only.cpp`,
`tests/suites/1077-the-legacy-regexp-statics-and-compile.cpp` (oracle
reversed).

## Described in

Annex B's legacy RegExp statics and `RegExp.prototype.compile`, as
pinned in test262 `annexB/built-ins/RegExp/legacy-accessors/` and
`annexB/built-ins/RegExp/prototype/compile/` at the pinned commit
`2e58f87d8350`.
