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

## The other `length` writers (the mend)

With the count an ordinary property, the array methods and the readers that
took the count from the element storage stopped raising it, and some reads went
wrong. The mend, against the branch base `a65a8f5` (not the moving `origin/main`):

- `dense_path` (`src/js/BuiltinsArray.cpp`) is false for an arguments object, so
  `push`, `unshift`, `splice` and the rest take the standard's index-by-index
  path and write `length` through `set_length_or_throw`. Sloppy `push` gives 4
  and walks the pushed value.
- `ToLength` of `length` (`src/js/JsValue.cpp` argument-list conversion,
  `src/js/JsOps.cpp` `visit_elements`, `src/js/BuiltinsJson.cpp`) clamps a negative
  or NaN value to 0, as ToLength does. Before, `arguments.length = -1` made
  `Array.from` and `for…of` walk a count of about 2^64 and run out of memory; now
  both give nothing.
- `descriptor_for` (`src/js/BuiltinsObject.cpp`) describes an arguments `length`
  with its stored value, not a number, and a deleted one is no own property.
- `defineProperty(arguments, "length", {value})` takes the ordinary define path,
  so the attributes it does not name are kept (`configurable` stays true).
- A read-only `length` does not refuse a place past the end on an arguments object.

Measured on the Lander's pages, against the base build: `len` (4,421 lines)
differs from Node on 1,977 lines on the base and 336 with the change; `ar`
(4,533 lines) on 490 and 218. Lines the base gets right and the change gets
wrong: 0 on both pages. The 336 `len` lines are the `Symbol.iterator` key in
`Object.getOwnPropertyNames(arguments)` (see "What is still open").

## What it measures

`tests/suites/1027-an-arguments-length-is-the-count-of-arguments.cpp` (the rows
above) and `tests/suites/1027-the-other-length-writers-keep-their-answers.cpp`
(the mend). Each aborts without its change and passes with it. The same programs
run in `build/litebird` and in Node agree.

test262 against the base build (`tools/conformance/run_test262.py`):
`language/arguments-object` and `language/statements/for-of` gain six passes and
lose none, including `10.6-6-2.js`, `10.6-7-1.js`, and the two for-of mutation
tests. The whole tree in one run gains none and loses one, `expressions/object/
fn-name-class.js`; the same binary (main against main) gave that test both
results on two runs, so the loss is run-to-run noise, not this change.

## What is still open

Nothing in task 1015. Two differences from Node are in other rows and are not
changed here: `JSON.stringify(arguments)` writes an array where Node writes an
object (task 1023's row, "a mapped `arguments` object is an array to
`JSON.stringify`"), and `Object.getOwnPropertyNames(arguments)` lists
`Symbol.iterator`, which is an own symbol-keyed property in the standard and is
kept as a string key here (the symbol-key row).
