# Relational operators convert left before right for `>` and `<=`

**Both operands of a relational expression are evaluated
left-to-right, and then both are converted with `ToPrimitive`,
left first — for `<`, `>`, `<=` and `>=` alike.** Litebird agrees
for `<` and `>=` and reverses the conversions for `>` and `<=`:
both evaluators implement those two operators by calling the
less-than helper (`js_less_than`) on swapped operands, and the
helper converts its first argument first, so the right operand's
`valueOf` runs before the left one's. With throwing conversions,
`x > y` throws "y" here where Chromium 158 throws "x"; with logging
conversions the order is primR, primL against Chromium's primL,
primR (probed differentially for all four operators; expressions
evaluate left-to-right in both). Measured on the pinned test262
(2e58f87d8350): `language/expressions/greater-than/S11.8.2_A2.3_T1.js`
and `language/expressions/less-than-or-equal/S11.8.3_A2.3_T1.js`
fail on this alone. The comparison itself is unaffected — only the
conversion order changes: convert left, then right, then compare
with the operands swapped as now. Checked beside it and left alone:
the prefix/postfix-increment `ToPropertyKey`-once cases (Chromium
converts twice, as Litebird does — the same pin-ahead family as
compound assignment), and the `with`-environment proxy trap-log
cases (Chromium's log matches Litebird's on the get/call/set shapes;
only its compound-assignment re-resolution differs, a separate shape
from conversion order).

## Files

`src/js/JsEval.cpp` (the binary-operator cases for `>` and `<=`),
`src/js/VM.cpp` (the same four opcodes, same swap)

## Described in

Phase 1738 / finding 1738; ECMA-262 §13.5.2 (RelationalExpression:
evaluate the operands in order, convert, then compare — the `>`
form compares right-to-left without converting right-to-left);
test262 `language/expressions/greater-than/S11.8.2_A2.3_T1.js` and
`language/expressions/less-than-or-equal/S11.8.3_A2.3_T1.js` at the
pinned commit.
