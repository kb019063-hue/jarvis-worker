# Finding 711 — a view kept its name without its tag

**Severity:** a wrong brand in `Object.prototype.toString`, for a script that
deletes `%TypedArray%.prototype[Symbol.toStringTag]`. The engine answered
`[object Uint8Array]` for the view; Node v22.22.3 answers `[object Object]`.

**Found by:** row 80's "Still open, measured" clause, which said a typed array
instance brands itself from its slot, and that Node keeps the name when the tag
is deleted. Measured against Node, that second half is backwards: deleting the
accessor on Node leaves `[object Object]`. The engine did the opposite.

**Cause:** `object_tag` in `src/js/BuiltinsObject.cpp` asked the view's own
[[TypedArrayName]] after the tag lookup found nothing, and returned it. Its
comment said Node does the same. It does not.

**Why the standard agrees with Node:** §20.1.3.6 builds `builtinTag` from a
short list of internal slots (Array, Arguments, Function, Error, Boolean,
Number, String, Date, RegExp). A typed array is not on that list, so its
`builtinTag` is `"Object"`. A view's name comes from §23.2.3.38, the accessor
on `%TypedArray%.prototype`, and nothing else.

**What changed:** `object_tag` returns `"Object"` when no tag is found. The
slot fallback is gone. Phase 711 records the change.

**What this does not change:** a view with its accessor intact still answers
its own type, a replaced getter still answers the script's value, and a write
to a view's tag still changes nothing.
