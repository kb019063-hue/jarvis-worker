# Finding 587: Array length was converted only once

Both `define_own_property` in `BuiltinsObject.cpp` and the array `length`
branch of `JsValue::set_property` performed one `ToNumber`, then checked
that result for an integral unsigned 32-bit length. That is equivalent for
primitive numbers, but not for objects with conversion hooks.

ArraySetLength requires `ToUint32(value)` followed by a separate
`ToNumber(value)`, comparing those two results with SameValueZero before
reading the current length descriptor. Its explicit note calls the double
conversion legacy behaviour dating to the second edition.

For example, a `valueOf` returning `3.9` and then `3` should set length to
3, while a hook returning `2` and then `3` must throw RangeError. The old
code rejected the former and accepted the latter. It also omitted a throw,
Symbol result, property lookup or other side effect of the second conversion.

The assignment path additionally checked writability only before conversion.
A hook could make length readonly and the write would still proceed. Keep
the pre-conversion check required by OrdinarySet, but reread the current
descriptor after both conversions, accepting a same-value definition without
erasing its readonly attributes and refusing a changed value.

Both paths now compute `js_to_uint32(js_to_number(original))`, call
`js_to_number(original)` again and compare the results. No conversion hooks
or property-map iterators are cached across these calls.

The 199-check regression covers six entry points and passes in Node
v22.22.3. The saved base fails 141 checks; the fixed engine passes all 199.
Paired test262 runs gain both array-length coercion-order tests and lose none:
1,811 to 1,813 passes of 1,823 selected tests.

See [Phase 587](../phases/587-array-length-coercion.md) for references,
reproduction, remaining failures and broader validation.
