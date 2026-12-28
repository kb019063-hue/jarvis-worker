# The count of arguments is not raised by a place written past it

**Finding 1027.** An `arguments` object's `length` is an own data property, the
number of arguments passed (ECMA-262 §10.4.4.1 step 7), and nothing in §10.4.4
raises it. The engine had built the object as an Array (`make_array`), so writing
`arguments[3]` in a three-argument call raised the length to four, `length` was
non-configurable, and `arguments.length = -1` was refused as an array length.
A `for…of` that writes the place it reads then never ended, because each write
raised the bound the loop reads.

The count is now an own entry of the property map, and the places an arguments
object takes past it are stored without moving it. A length assignment is an
ordinary write. The answers match Node v22.22.3 and test262's
`arguments-object/10.6-6-2.js`, `10.6-7-1.js`, and
`for-of/arguments-mapped-mutation.js`.

The other writers of an arguments object's `length` (`push`, `unshift`, `splice`,
`Reflect.set`) keep Node's answers: `push` goes through the standard's
index-by-index path, which writes the count, because the dense path no longer
takes arguments objects. A negative `length` reads as zero where it is converted
to a count (`Array.from`, `for…of`, `apply`), and `delete arguments.length` leaves
`apply` with no arguments. Suite `tests/suites/1027-the-other-length-writers-keep-their-answers.cpp`.
