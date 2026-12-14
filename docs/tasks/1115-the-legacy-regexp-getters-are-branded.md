# Annex B.2.5.2's getters throw for a receiver that is not `%RegExp%`, and the seventeen phantom setters are gone

Annex B.2.5.2's nineteen legacy static accessors on `RegExp` carry two
things the engine's did not. `GetLegacyRegExpStaticProperty` (B.2.5.3,
step 2) is `If SameValue(C, thisValue) is false, throw a TypeError`, so
every getter refuses a receiver that is not the realm's own `%RegExp%`
— an instance, `RegExp.prototype`, a subclass constructor, a
primitive. `SetLegacyRegExpStaticProperty` (B.2.5.4, step 1) repeats
the check for the setter. And B.2.5.2's table gives a setter to
`input`/`$_` alone: `Object.getOwnPropertyDescriptor(RegExp, "$1").set`
is `undefined`, not a function that swallows its argument. Seventeen
test262 files fail on the pair (six `this-not-regexp-constructor`, six
`this-subclass-constructor`, five `prop-desc`); the six
`this-cross-realm-constructor` files are the `$262` gap and are not
this row's.

The rule, measured on 14 December 2026 in Chromium 158 through
`tools/watch/chrome.sh` (with `WATCH_SANDBOX` the repository root — npm
puts `@sparticuz/chromium` into `build/reference` on first use) and in
Node v22.22.3: the two answer **identically**, both unbranded, both
with a setter on every name — the standard leads the browser here, and
`docs/rules/landing.md`, "Where the standard leads", governs (the
note in the pull request carries the second measure line by line and
the pattern `leg` for the table). A page that reads `RegExp.$1` or
writes `RegExp.input` as such is untouched; what it costs a page that
does not: `desc.get.call(x)` and friends are a `TypeError` where V8
answered a string. The brand comparison is `identity()`, captured bare
in the wrapper — a `JsValue` capture roots the constructor's property
map for the collector's balance (suite 1008), see finding 1115.

## Files

`src/js/BuiltinsRegExp.cpp`, `tests/suites/1115-*.cpp`,
`tests/suites/1077-the-legacy-regexp-statics-and-compile.cpp` (its
pins of the old behaviour)

## Described in

ECMA-262 Annex B.2.5.2 (the nineteen static accessors),
B.2.5.3 (`GetLegacyRegExpStaticProperty`),
B.2.5.4 (`SetLegacyRegExpStaticProperty`); test262
`annexB/built-ins/RegExp/legacy-accessors/*`;
`tools/conformance/run_test262.py`; Chromium 158 via
`tools/watch/chrome.sh`

## Note

**Still open:** the six `this-cross-realm-constructor.js` files want
the test262 `$262` harness object, which no runner in this tree
provides (named by several rows, none of this one's). The two points
of Annex B.2.5 finding 1077 left deliberately unfollowed stand
unchanged: `lastParen` is the span of the highest-numbered group, not
the last that participated, and B.2.5.1 step 2's refusal of a subclass
receiver in `compile` is not followed (Node accepts it).
