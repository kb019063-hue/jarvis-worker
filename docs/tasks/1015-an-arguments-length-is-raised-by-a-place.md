# An `arguments` object's `length` follows a place written past its end

Found by Phase 1015 (this pull request) while it was measuring the `for…of`
over a mapped `arguments` object; not fixed there, and not the same defect.

A sloppy function's `arguments` object is built here with `make_array`, so it
is an Array exotic whose `length` is the array's: writing a place past the end
raises it. §10.4.4.1 gives an `arguments` object an **own data property**
`length` that is the count of arguments passed, and nothing in §10.4.4 raises
it — `arguments[3] = 1` in a three-argument call adds a place and leaves the
count alone.

```
(function () { arguments[3] = NaN; return arguments.length; })(1, 2, 3)
    Node v22.22.3:  3
    here:           4
```

test262's `language/statements/for-of/arguments-mapped-mutation.js` and
`arguments-unmapped-mutation.js` are the failure this produces: the loop steps
`i` and writes `arguments[i] *= 2` with `i` equal to the count, the write
raises `length` here, and the walk (which reads `length` each step) never
ends — the engine hangs on that page where Node ends after three steps. Both
tests fail with `argument at index 3`.

The same page shape answers a `RangeError` where two others expect a
`TypeError` (`language/arguments-object/10.6-6-2.js`, `10.6-7-1.js`), which is
worth measuring at the same time: an `arguments` object is not an array, and
`arguments.length = -1` is not an `ArraySetLength` call that throws.

**Still open:** all of it — an own `length` that is writable, non-enumerable,
non-configurable and never raised; what `arguments.length = n` does (it is an
ordinary data property write, so it may be `n`); and the two `TypeError`
cases.

## Files

`src/js/JsEval.cpp` (`make_arguments_object`), `src/js/JsValue.cpp` (the array
path's `length` write, which is where the raise is), `src/js/JsOps.cpp`
(`visit_elements` reads `length` each step), a suite of its own.

## Described in

ECMA-262 §10.4.4.1 (CreateUnmappedArgumentsObject, step 7's `length`),
§10.4.4.2 (CreateMappedArgumentsObject, the same step), §10.6 (`arguments`
object); test262 `language/statements/for-of/arguments-mapped-mutation.js`,
`arguments-unmapped-mutation.js`, `language/arguments-object/10.6-6-2.js`,
`10.6-7-1.js`; Phase 1015 (`docs/phases/1015-a-mapped-arguments-is-walked-by-its-iterator.md`),
which fixed the walk over a mapped object and left this.

## Note

Reproduce with the engine against the two test262 pages, or with the one-line
`arguments[3] = NaN` above: the three-argument call answers 4. Changing the
object's `length` is a change to how `arguments` is built, not to iteration,
so it is a row of its own.

**Done in Phase 1027** ([phase](docs/phases/1027-an-arguments-length-is-the-count-of-arguments.md), [finding](docs/findings/1027-the-count-is-not-raised-by-a-place.md)): the count is the own `length` (writable, configurable, not enumerable), a place past it does not raise it, a length write is an ordinary write, and a delete removes it, as Node v22 answers. test262's `for-of/arguments-mapped-mutation.js` and `arguments-object/10.6-6-2.js` and `10.6-7-1.js` agree with Node.
