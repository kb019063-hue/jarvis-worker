# `document.all` is the [[IsHTMLDDA]] exotic object

**Phase 1725, finding 1725.** `JsValue::make_html_dda()` (in
`src/js/JsOps.cpp`, beside `js_make_method`) builds the exotic: a
method-shaped native function — not a constructor, so `new` and
`class extends` refuse it with a TypeError — whose body returns
null under any this and any arguments, flagged `html_dda` on the
value's shared payload. The masquerades sit at the three
operations that specify them:

- **typeof** — `js_typeof` and `js_typeof_value` answer
  "undefined" for a flagged value before the type switch
  (TypeofMasquerade).
- **Truthiness** — `JsValue::is_truthy` answers false for a flagged
  value, so `if (document.all)` and `!document.all` behave.
- **Abstract equality** — `js_loose_equals` decides first, before
  the same-type fast path: a flagged operand equals only null,
  undefined, or another flagged object, and is never converted —
  hence `document.all == false` is false though the object is
  falsy, and two realms' exotics compare equal.

What is *not* special-cased matters as much: `===`, `Object.is`
and SameValueZero see an ordinary function identity, which is
what the strict-equals and `Object/is` files pin.

`Document.prototype.all` is a new getter-only accessor returning
one exotic per document via the bindings' `cached()` helper (the
`implementation` pattern). It was previously absent entirely —
reading it fell through to undefined. The runner's HOST_HOOKS now
set `$262.IsHTMLDDA: document.all`, replacing a comment that had
documented the honest absence; the hook hands over the engine's
own object, so identity between `$262.IsHTMLDDA` and
`document.all` holds in the test realm.

Suite 1725 pins the masquerades, the equality table, the
non-constructor refusal (including that `prototype` is never
read), the GetMethod/call paths, and the not-undefined behaviour
of defaults, coalesce, destructuring and switch.

Measured at the pinned commit `2e58f87d8350`: `annexB` 35
failures of 1,086 → **10** (the 25 `emulates-undefined` files
gained, none lost); the graded set identical at 15,669 of 15,686.
