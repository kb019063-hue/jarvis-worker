# An `arguments` object's `length` is the count of arguments

**Phase 1027, finding 1027.** Task 1015 (the row "An `arguments` object's
`length` follows a place written past its end") lists what is open in
`arguments.length`. An `arguments` object was built with `make_array`, so it was
an Array exotic: writing a place past the end raised its `length`, the
`length` was non-configurable, `arguments.length = -1` threw a RangeError, and
`for…of` over `arguments[i] *= 2` never ended (test262's
`language/statements/for-of/arguments-mapped-mutation.js` hung on it).

| the program | before (main) | after | Node v22.22.3 |
| :--- | :--- | :--- | :--- |
| `arguments[3] = NaN` in a 3-argument call, then `arguments.length` | `4` | `3` | `3` |
| the descriptor of `length` (writable, enumerable, configurable) | `true,false,false` | `true,false,true` | `true,false,true` |
| `arguments.length = -1` | RangeError | stored (`-1`) | stored |
| `delete arguments.length`, then `arguments.length` | `false`, `2` | `true`, `undefined` | `true`, `undefined` |
| `Object.defineProperty(arguments, 'length', {value: 5})` | not measured | `5` | `5` |
| `[...arguments]` after `arguments[3] = 1` (3 arguments) | not measured | 3 | 3 |
| `for…of` over `arguments`, body writes `arguments[i] *= 2` | the test262 page never ends (as the task measured) | `1, 4, 6`, three steps | `1, 4, 6` |

test262 `language/arguments-object/10.6-6-2.js` (the attributes of `length`) and
`10.6-7-1.js` (an inherited `length` accessor on `Object.prototype` is not
called) pass, as they do in Node.

## The change

- `make_arguments_object` (`src/js/JsEval.cpp`) gives the object an own `length`
  entry in its property map, the count of arguments, with `Writable |
  Configurable` and not enumerable (§10.4.4.1 step 7). An array's `length` is
  its entry when it has one, so the count is what the object answers.
- `set_property` (`src/js/JsValue.cpp`): a place written past the count is stored
  as before, but the count is not raised, for an arguments object. This is the
  two places that raised the entry for an index write.
- The `length` assignment on an arguments object is an ordinary data write, with
  no ArraySetLength conversion, so any value is stored (§10.4.4 has no such
  step). The places are left alone.
- `delete` removes an arguments object's `length`, since it is configurable. The
  reads that fall back to the element count (the own read, the prototype walk and
  the two `has` checks) answer for an arguments object only while its entry is
  there, so a deleted `length` reads `undefined`.

## What it measures

`tests/suites/1027-an-arguments-length-is-the-count-of-arguments.cpp`, one `TEST`
with the rows above. It aborts on main and passes with the change. The same
programs run in `build/litebird` and in Node agree.

## What is still open

Nothing in task 1015. Two differences from Node are in other rows and are not
changed here: `JSON.stringify(arguments)` writes an array where Node writes an
object (task 1023's row, "a mapped `arguments` object is an array to
`JSON.stringify`"), and `Object.getOwnPropertyNames(arguments)` lists
`Symbol.iterator`, which is an own symbol-keyed property in the standard and is
kept as a string key here (the symbol-key row).
