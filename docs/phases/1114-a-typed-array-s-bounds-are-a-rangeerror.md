# Phase 1114 — A typed array's bounds are a RangeError

- **Finding:** [1114 — The constructor said no in the wrong sentence](../findings/1114-the-sentence-the-constructor-said-no-in.md)
- **Suite:** `tests/suites/1114-a-typed-array-s-bounds-are-a-rangeerror.cpp`
- **Pull request:** `#1114`
- **Date:** 2026-12-14

## What the engine was asked, and what it answered

A probe of the typed arrays on `main` at `d6b9722`, the same script through
Node v22.22.3, through Chromium 158 (`tools/watch/chrome.sh`) and through
`build/litebird`, found seven places where the engine refuses what the
standard refuses and in the wrong sentence, and one where it does not refuse at
all:

```js
new Uint8Array(-1)                          // Node, Chromium: RangeError   main: TypeError
new Uint8Array(new ArrayBuffer(8), -1)      // RangeError                   TypeError
new Uint8Array(new ArrayBuffer(8), 9)       // RangeError                   TypeError
new Uint32Array(new ArrayBuffer(8), 0, 3)   // RangeError                   TypeError
new Uint16Array(new ArrayBuffer(8), 1)      // RangeError                   TypeError
new Uint16Array(new ArrayBuffer(7))         // RangeError                   TypeError
Uint8Array.from(null)                       // TypeError                    a view of nothing
Uint8Array.from(undefined)                  // TypeError                    a view of nothing
```

The rest of the probe — the methods, the element conversions, the descriptors,
`DataView`, the detached-buffer cases — answered as Node and Chromium do, and
the first line of the audit was that there was very little to find. What was
found came from one helper and one missing conversion; the finding has the code
and the section numbers.

## What changed (`src/js/TypedArray.cpp`)

1. **`to_index` carries the word.** `to_index(value, what, word = "index")`
   throws RangeError for a negative or too-large number and names the number the
   way the caller's argument does — `"byteOffset"` and `"length"` for a typed
   array's constructor, `"index"` for a `DataView`'s byteOffset, which is what
   it already said.
2. **The constructor's numbers are ToIndex.** `require_count` is removed; the
   length, the byteOffset and the length-into-the-buffer are `to_index`, so
   `new Uint8Array(-1)` is `RangeError: Uint8Array: the length must not be
   negative` and `new Uint8Array(buffer, -1)` names the byteOffset.
3. **The five bounds checks throw RangeError**: the byteOffset a multiple of the
   element size, the byteOffset past the end of the buffer, the buffer length a
   multiple of it (now its own sentence, where the two were one), and the view
   running past the end of the buffer, at both places the constructor asks
   (before `NewTarget.prototype` is resolved and again after it). A detached
   buffer stays the TypeError §23.2.5.1 says it is.
4. **`%TypedArray%.from` does its ToObject.** `null` and `undefined` are a
   TypeError before anything asks for an iterator.

`tests/test_suite.cpp`'s typed-array suite asserted the old sentence four
times; each of the four is now `RangeError`, with a comment saying which
section it comes from, and the four are the only lines of that suite this phase
touches.

## Oracle

The suite holds **39 lines**, and they are Node v22.22.3's and Chromium 158's
line for line: the same script printed them through `node`, through
`tools/watch/chrome.sh` and through `build/litebird`, and the three outputs were
identical before the suite was written. They are the name of every refusal the
phase changes, beside the cases that must go on answering: a length of 3, a
`-0` and a `1.9`, a window into a buffer, a view made from another view,
`from` of an array, of a string and of an `Iterable`, `set` with an offset that
is inside and one that is not, `subarray(-1)`, and a `DataView` of a window and
of one past the end.

    node /tmp/probe/p5.js                                   # 39 lines
    tools/watch/chrome.sh /tmp/probe/probe1.html /tmp/probe/p5.js   # the same 39
    ./build/litebird --run-script /tmp/probe/p5.js /tmp/probe/probe1.html  # the same 39

`make test`: **all 1006 engine test suites passed**, the cross-origin suite 114
checks and 0 failures. `make js-conformance` is **1,154/1,158** before and
after — the corpus asks none of the eight programs, which is why this needed a
probe rather than a report — and `make dom-conformance` is unchanged. test262
was not run: the sandbox has no checkout of it, and the four sentences are not
in the directories the last two phases measured.

## What is still open

- **The sentences themselves are this engine's.** Node says *Invalid typed array
  length: -1* and *Start offset -1 is outside the bounds of the buffer*;
  Chromium says its own words for each. The name is what a program can branch
  on, and it is now right; the wording is deliberately the engine's, as
  `Illegal invocation` is in finding 1076.
- **`BigInt`.** The probe could not run a typed-array page with a bigint in it:
  `BigInt` is undefined, `1n` does not parse and `BigInt64Array` does not exist.
  `ROADMAP.md` row 8 names it as what is left of the language tier, and it is
  not this file's work.

## Files

`src/js/TypedArray.cpp`, `tests/test_suite.cpp` (four assertions in the
typed-array suite), `tests/suites/1114-a-typed-array-s-bounds-are-a-rangeerror.cpp`
