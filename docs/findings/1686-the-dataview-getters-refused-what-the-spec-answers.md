# Finding 1686: The DataView getters refused what the spec answers

**`DataView.prototype.byteLength` and `byteOffset` threw a TypeError for
every out-of-bounds view, where §25.3.3.4 and §25.3.3.5 answer `+0`** — six
test262 tests in `built-ins/DataView/prototype/{byteLength,byteOffset}`
failed on it, measured 29 December 2026 at the pinned corpus `2e58f87d8350`.

The engine shared one helper between the getters and the element accessors:
`require_dataview` threw `TypeError: get DataView.prototype.<name>: the
buffer was detached or resized out of bounds` whenever `is_out_of_bounds`
held. For `getInt8` and friends that is the spec's own refusal — those are
doors into the bytes, and an out-of-bounds access is refused. The getters
are not doors: they ask the view's geometry, and the spec's answer is a
number for every view, whatever its buffer did after the view was made:

- a **fixed** view whose resizable buffer shrank beneath its end —
  `new DataView(new ArrayBuffer(4, {maxByteLength: 5}), 1, 2)` after
  `ab.resize(2)` — answers 0 from both;
- a **tracking** view whose buffer shrank to or past its offset answers 0
  from `byteLength`, and `byteOffset` is its own offset while the offset is
  still inside the buffer (the NOTE in IsViewOutOfBounds keeps a 0-length
  view whose offset *is* the buffer's length in bounds — byteOffset stays 1
  there, not 0) and 0 only past it;
- a **detached** buffer answers 0 from both, and `buffer` already answered
  the detached buffer object.

test262 had the getters throwing until
[#5137](https://github.com/tc39/test262/pull/5137) ("Expect
`DataView.prototype.{byteLength,byteOffset}` not to throw when out of
bounds", 26 October 2026) rewrote the six files from
`assert.throws(TypeError, ...)` to `assert.sameValue(..., 0)`; the pinned
corpus (cut 11 November 2026) carries the new tests.

**Node v22.22.3 and Chromium 158.0.0 both still throw here** — measured
through `node -e` and `tools/watch/chrome.sh` on 29 December 2026, the four
shapes above all TypeError in both. The engine follows the spec against both
oracles at once, the same fork the 1532 phase took (there the standard said
TypeError where Node said SyntaxError; here the standard says a number where
both browsers still say TypeError). The typed array's own getters already
answered 0 (`IsTypedArrayOutOfBounds` → 0, from the resizable work), so the
fix was two lines of routing, one helper, and the six tests.
