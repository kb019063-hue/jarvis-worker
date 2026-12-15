# Finding 1114 — The constructor said no in the wrong sentence

- **Phase:** [1114 — A typed array's bounds are a RangeError](../phases/1114-a-typed-array-s-bounds-are-a-rangeerror.md)
- **Suite:** `tests/suites/1114-a-typed-array-s-bounds-are-a-rangeerror.cpp`
- **Date:** 2026-12-14

## Root cause

`src/js/TypedArray.cpp` read the three numbers a typed array's constructor takes —
the length, the byteOffset and the length-into-the-buffer — with one local
helper, `require_count`:

```cpp
double require_count(const JsValue& argument, const char* what) {
    const double integer = to_integer_or_infinity(js_to_number(argument));
    if (integer < 0) js_throw_type_error(std::string(what) + ": length must not be negative");
    return integer;
}
```

Three faults came out of that one function, and a fourth out of the door beside
it:

1. **A negative length is a TypeError there and a RangeError in the standard.**
   §23.2.5.1 step 3 is `Let elementLength be ? ToIndex(length)`, and ToIndex
   (§7.1.13) throws a **RangeError** for a negative or too-large integer.
2. **The byteOffset was read with the same helper**, so it said *length must not
   be negative* about an offset and said it as a TypeError. §23.2.5.1 reads it
   with `? ToIndex(byteOffset)` too.
3. **Every bounds check was a TypeError.** §23.2.5.1 throws a RangeError four
   times: the byteOffset not a multiple of the element size, the buffer length
   not a multiple of it, the offset past the end of the buffer, and the view
   running past the end of the buffer (`offset + newByteLength × elementSize >
   bufferByteLength`). Only a **detached** buffer is a TypeError, and it was
   already one.
4. **`%TypedArray%.from` never converted its argument.** §23.2.2.1 step 3 is
   `Let arrayLike be ! ToObject(items)`, which throws a TypeError for `null` and
   `undefined`. `typed_array_from_impl` went straight to `js_iterator_method`
   and then to `source.get_property("length")`, so `Uint8Array.from(null)` and
   `from(undefined)` answered a view of **no elements** — a program that a
   browser stops ran here, and ran as if it had been given `[]`.

The five typed-array constructors had been right about *what* they refuse since
Phase 106 and wrong about the sentence; `tests/test_suite.cpp` had written the
wrong sentence down four times
(`errName(function () { new Uint8Array(-1); }) == "TypeError"`), so the suite
held the engine to the fault rather than to the standard.

## The fix

`require_count` is gone. The constructor reads its numbers with the `to_index`
helper the `DataView` constructor already had — `? ToIndex`, a RangeError on a
negative or too-large number — which grew the word its sentence calls the number
(`to_index(value, what, "byteOffset" | "length" | "index")` for a DataView
offset, which is still an index), and the five bounds checks in the constructor
and in `make_view_data` throw RangeError. `typed_array_from_impl` refuses
`null` and `undefined` before it asks for an iterator.

## Bite proof

Against Node v22.22.3 and Chromium 158, both on the page below, on `main` at
`d6b9722` and at this head:

| the program | Node 22 / Chromium 158 | `main` | this head |
| :--- | :--- | :--- | :--- |
| `new Uint8Array(-1)` | RangeError | TypeError: length must not be negative | RangeError |
| `new Uint8Array(new ArrayBuffer(8), -1)` | RangeError | TypeError: length must not be negative | RangeError: the byteOffset must not be negative |
| `new Uint8Array(new ArrayBuffer(8), 9)` | RangeError | TypeError: the buffer length is not a multiple of the element size | RangeError: the byteOffset is past the end of the buffer |
| `new Uint8Array(new ArrayBuffer(8), 0, 9)` | RangeError | TypeError: the view runs past the end of the buffer | RangeError: the view runs past the end of the buffer |
| `new Uint16Array(new ArrayBuffer(8), 1)` | RangeError | TypeError: the offset is not a multiple of the element size | RangeError: the byteOffset is not a multiple of the element size |
| `new Uint16Array(new ArrayBuffer(7))` | RangeError | TypeError | RangeError |
| `Uint8Array.from(null)` | TypeError | an empty view | TypeError |
| `Uint8Array.from(undefined)` | TypeError | an empty view | TypeError |

`make js-conformance` is **1,154/1,158** before and after: the corpus never asks
any of the eight, which is why this took a probe of its own rather than a
report.

## What the probe found beside it

`typeof BigInt` is `"undefined"`, `1n` is a SyntaxError and `BigInt64Array` does
not exist — `ROADMAP.md` row 8 has said so ("What is left of this row:
`SharedArrayBuffer`, and **BigInt**"), and a probe of the typed arrays runs into
it at the first bigint literal. Not this file's, and not this phase's.
