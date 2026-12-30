# Private elements refuse non-extensible objects

**Phase 1679, finding 1679.** `define_private` and
`define_private_accessor` in `src/js/JsValue.cpp` now refuse a
fresh element on a non-extensible receiver with a TypeError,
"Cannot add a private element to a non-extensible object", in
`src/js/JsValue.cpp` only:

- **Placement.** Both functions already held the property cell for
  the duplicate-name check, so the extensible check sits beside it:
  duplicate first (PrivateFieldAdd step 1), extensible second
  (step 2), as the pinned file quotes them. It runs only when
  `reinstall` is false — a private accessor's second half is one
  member written twice, and static installs during class
  definition run on a class that is still extensible — so the
  reinstall paths are untouched.
- **Order.** DefineField evaluates the initializer before the
  element is added, and the evaluator keeps that order, so an
  initializer that seals `this` is seen sealed by the check; the
  pinned file's initializer scenario passes on that order alone,
  with no special case.

Suite 651 was the phase that chose the old behaviour from
measurements, and suite 1512 pinned its private-field consequence;
both now expect the TypeError and say which phase changed their
minds. Suite 1679 pins the six refused shapes (subclass field,
method and accessor over a sealing base; initializer sealing
`this`; return-override field and method) and the two controls
that still install.

Measured at the pinned commit `2e58f87d8350`: the graded set
15,669 → **15,671** of 15,686 (the two
`private-class-field-on-nonextensible` files gained, none lost,
15 failures remain); `annexB` unchanged at 35 failures of 1,086.
