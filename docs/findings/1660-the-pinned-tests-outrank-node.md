# Finding 1660 — the pinned tests outrank Node, and two spec rules can collide on a name

**Finding 1660, Phase 1660.** Phase 1077 installed the legacy RegExp
statics by measuring Node v22.22.3 and matching it byte for byte,
documenting the places test262's `esid: pending` files disagreed.
Phase 1660 reversed that call and gained the 25 files: the getters
are branded, the span names are getter-only, and `compile` refuses
subclass and cross-realm receivers. The lesson is about oracles.
Node is a good probe for behavior nothing pins down, but where the
pinned test262 files take a position — here, quoted straight from
Annex B's GetLegacyRegExpStaticProperty — they are the conformance
target this repository measures itself by, and an engine that matches
Node instead is simply wrong by the scoreboard it chose. When the two
disagree, follow the pin and say so in the code, as the new comments
in `BuiltinsRegExp.cpp` do.

Two mechanics are worth keeping. First, the brand check resolves
%RegExp% from the callee's realm at call time instead of capturing
the constructor: suite 1008's GC-delta assertion is the standing
evidence that a captured cell which reaches back to its capturing
function leaks its graph per realm forever (finding 1633), and the
legacy accessors sit on the very constructor a capture would hold.
Second, the four alias getters (`$&`, `$+`, `` $` ``, `$'`) are named
bare `get`/`set`, not the full `get $&` SetFunctionName would give.
The full name is what Node produces, but its `Function.prototype.toString`
— `function get $&() { [native code] }` — is not parseable
NativeFunction syntax, and the graded
`built-in-function-object.js` walks every intrinsic accessor through
exactly that scanner: measured with the harness's own validator,
Node's string is rejected there too, so V8 fails that file for the
same reason. Two spec requirements collide on these four names; the
graded file decides, and no pinned test checks the aliases' getter
names. Identifier-shaped keys (`$1`, `input`, `lastMatch`…) keep
their full names.

On `compile`: the spec's gate is a construction-time
`[[LegacyFeaturesEnabled]]` slot, set true only for plain intrinsic
construction. The implementation checks the receiver's [[Prototype]]
against this realm's %RegExp.prototype% instead, which separates
every pinned case (plain instance passes; subclass and cross-realm
refuse, with the callee realm's TypeError). The separating case — a
subclass instance whose prototype is reset to %RegExp.prototype%
after construction — is untested by the pin; the slot would refuse,
the prototype check passes. Noted here so the approximation is a
choice on record, not an accident.

Measured on base `956680f`: `annexB` 60 failures → 35 (25 gained,
0 lost), `built-ins/RegExp` and `built-ins/Function` clean, graded
set identical at 15,669 of 15,686.
