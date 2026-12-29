# The legacy RegExp statics are branded, and compile refuses foreign instances

**Phase 1660, finding 1660.** The annex B legacy statics were installed
the way Node v22.22.3 answers — unbranded getters, inert setters on
every name — a deviation Phase 1077 documented while its suite pinned
Node's answers byte for byte. test262's annex B files pin the spec's
shape instead, and this change installs that, in
`src/js/BuiltinsRegExp.cpp` only:

- **Branding.** Every getter and the `input`/`$_` setter first performs
  GetLegacyRegExpStaticProperty's identity step: unless the receiver
  is %RegExp% itself (SameValue), a TypeError. The constructor is
  resolved capturelessly from the current realm — the callee's, while
  a native runs — through its `RegExp` global, because capturing the
  constructor value in the lambdas would close a cycle through an edge
  the collector cannot trace (the accessors live on the constructor;
  finding 1633's rule, suite 1008's evidence).
- **Shapes.** The seventeen span names (`$1`–`$9`, `lastMatch`/`$&`,
  `lastParen`/`$+`, `` leftContext/`$` ``, `rightContext`/`$'`) are
  getter-only: their descriptor `set` is undefined. Only `input`/`$_`
  keep a setter, which ToStrings after the brand check, as before. The
  four non-identifier alias getters (`$&`, `$+`, `` $` ``, `$'`) keep
  bare `get`/`set` names: the full names SetFunctionName would give
  make `Function.prototype.toString` sources the graded
  `built-in-function-object.js` scanner rejects as unparseable
  NativeFunction syntax — V8 fails that file the same way (measured
  with the harness validator in Node). Identifier-shaped keys keep
  their full names.
- **`RegExp.prototype.compile`** now requires the receiver's
  [[Prototype]] to be this realm's %RegExp.prototype% (after the
  existing [[RegExpMatcher]] check), refusing subclass instances and
  other realms' instances with a TypeError from the callee's realm.
  This stands in for the spec's construction-time
  `[[LegacyFeaturesEnabled]]` slot; a subclass instance whose
  prototype was later reset to %RegExp.prototype% would pass here
  where the slot would still refuse, and no pinned test separates the
  two (finding 1660).

Suite 1077's probe answered Node byte for byte, so its oracle was
reversed with the behavior: the `desc`, `ignored`, `branded`,
`no-argument` and `compile-subclass` lines now pin the test262
answers, and its header says why. Suite 1660 pins the shapes, the
branding (including cross-realm), the unchanged values and the
compile gate.

Measured at the pinned commit `2e58f87d8350` on base `956680f`:
`annexB` 60 failures of 1,086 → **35** (the 23 `legacy-accessors`
files and 2 `compile` files gained, none lost); `built-ins/RegExp`
and `built-ins/Function` clean; the graded set identical at 15,669
of 15,686 (`annexB` is outside it).
