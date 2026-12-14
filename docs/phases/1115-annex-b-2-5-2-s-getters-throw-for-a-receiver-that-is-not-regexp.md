# Annex B.2.5.2's getters throw for a receiver that is not `%RegExp%`, and the seventeen phantom setters are gone

**Phase 1115, [finding 1115](../findings/1115-the-legacy-regexp-getters-were-not-branded.md).**
`GetLegacyRegExpStaticProperty` (B.2.5.3, step 2) brands every legacy
static getter — `SameValue(C, thisValue)`, else a `TypeError` — and
`SetLegacyRegExpStaticProperty` (B.2.5.4, step 1) brands the setter.
The engine's nineteen accessors did neither: any receiver got the
stored string, and all nineteen names carried a setter where B.2.5.2's
table gives one to `input`/`$_` alone. Seventeen test262 files in
`annexB/built-ins/RegExp/legacy-accessors` fail on the pair.

## What changed

- `src/js/BuiltinsRegExp.cpp`'s legacy-statics block now installs the
  table in two installers: `accessor_with_setter` (`input`, `$_`) and
  `getter_only` (the other seventeen, descriptor `set` = `undefined`).
  Every getter is wrapped in one brand check against the realm's own
  constructor (`identity()`, what `strict_equals` compares), the setter
  runs the same check first, and the constructor is captured as a bare
  identity pointer — a `JsValue` capture in the wrapper roots the
  whole property map after the realm's death (suite 1008's GC balance
  reads it; see the finding).
- `tests/suites/1077-the-legacy-regexp-statics-and-compile.cpp`'s
  pins of the old behaviour are rewritten to the standard's answers:
  `desc` (set is `undefined`), `inert` (a strict write throws), and
  `unbranded`/`unbranded-regexp`/`no-argument-unbranded` (the two
  brand checks) — and `no-argument` now writes through
  `din.set.call(RegExp)`, which stores `"undefined"` as before.
- New `tests/suites/1115-the-legacy-regexp-getters-are-branded.cpp`
  pins the whole family: the nineteen descriptors and their `name`s,
  seventeen `set`s undefined and two setter pairs, a foreign-receiver
  matrix (nineteen receivers: primitives, `{}`, `[]`, regexps,
  `RegExp.prototype`, functions, other constructors, `globalThis`) for
  both the getter and the setter, the valid reads and writes, and the
  subclass constructor.

## Verification

- **test262, targeted, paired** (`before` = a base binary built from
  the branch point `d6b9722`, `now` = this tree, one corpus):
  `annexB/built-ins/RegExp/legacy-accessors` **1 → 18 of 24 (75%),
  17 gained, 0 lost**. The six that still fail are
  `this-cross-realm-constructor.js`, which wants the `$262` harness
  object no runner here provides.
- **test262, whole suite, paired** over `annexB built-ins language`:
  **39,096 → 39,113 of 47,967, 17 gained, 0 lost** — the seventeen,
  and nothing else (the set diff against the targeted run is empty).
  Recorded in `docs/metrics.json`.
- **Unit suites:** `make -j2 test` — all 1006 suites pass (1005 on the
  base tree plus this one), with 114/114 cross-origin checks. The
  mutation kill is the brand check itself: turning it off dies in the
  suites' `unbranded`/`foreign-*` lines on signal 6.
- **Three oracles, one probe** (`/tmp/probe/legacy-probe.js`, in the
  finding): Node v22.22.3 and Chromium 158 (`tools/watch/chrome.sh`,
  with `WATCH_SANDBOX` the repository root — the browser is put into
  `build/reference` by npm on first use) answer identically to each
  other and to `main`; this tree answers the standard. The probe's
  `desc`, `get-*`, `set-object`, `subclass-*` and `strict-write`
  lines are where the three part — fifteen lines, named in the finding.

## Where the standard leads

Chromium 158 does **not** brand these getters and keeps a setter on
every name (measured, 14 December 2026 — the note in the pull request
carries the probe and both outputs). Per `docs/rules/landing.md`,
"Where the standard leads", the three conditions:

1. **The standard is settled, and something other than this engine
   says what it asks.** B.2.5.2's table, B.2.5.3 step 2 and B.2.5.4
   step 1 are published text, and test262's own seventeen files
   (`this-not-regexp-constructor`, `this-subclass-constructor`,
   `prop-desc` ×5 and their aliases) run with both binaries: 1 gained
   by neither, 17 gained here, 0 lost. The probe's fifteen divergent
   lines are in the finding, each with all three answers.
2. **It is not risky for a page.** A page that reads `RegExp.$1` or
   writes `RegExp.input` as such is untouched: the valid-receiver
   lines of the probe are identical before and after, and the sloppy
   writes stay no-ops. What it costs a page that does not: calling one
   of these nineteen functions with a receiver that is not the realm's
   `RegExp` — `desc.get.call(someOtherThing)`, a subclass constructor's
   static read, a strict write to a getter-only name — is now a
   `TypeError` where V8 answered a string or nothing. Nothing else
   runs, and no script runs twice.
3. **The pattern for the table, proposed for Lander's row:** name it
   `leg`; the lines are those of the probe above,
   `^(desc-\$1|desc-lastMatch|get-(object|undefined|null|number|string|regexp|prototype|function|global)|set-object|subclass-(get|set)|strict-write)=`,
   with `leg.standard` beside the page. Every other line of the page
   is measured by the browser as before.

## Files

`src/js/BuiltinsRegExp.cpp`,
`tests/suites/1115-the-legacy-regexp-getters-are-branded.cpp`,
`tests/suites/1077-the-legacy-regexp-statics-and-compile.cpp`
