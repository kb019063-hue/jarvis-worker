# A DataView whose buffer shrank beneath it answers 0 from byteLength and byteOffset

**Answered in Phase 1686**
([phase](../phases/1686-a-dataviews-length-answers-zero-when-out-of-bounds.md),
[finding](../findings/1686-the-dataview-getters-refused-what-the-spec-answers.md)):
`DataView.prototype.byteLength` and `byteOffset` answer `+0` when
`IsViewOutOfBounds` holds — the fixed view under a shrunken resizable
buffer, the tracking view shrunk past its offset (with the NOTE's
0-length-at-offset boundary kept in bounds, byteOffset its own 1), and the
detached buffer — instead of the TypeError both Node v22.22.3 and
Chromium 158.0.0 still throw there (measured; the engine follows the spec
against both, the 1532 fork's shape). test262
[#5137](https://github.com/tc39/test262/pull/5137) put the six tests on this
reading and the pinned corpus carries them; test262 +6 with 0 lost, the
graded directories unmoved at 15,669. The element accessors keep their
refusal: those are doors into the bytes.

**Still open:** the four SAB tests of the same shape
(`byteLength/{return-bytelength,this-has-no-dataview-internal}-sab.js` and
`byteOffset/`'s pair) wait for SharedArrayBuffer — that row, not this one.
`make test`'s worker `wait_for` family (`worker_event_target...`,
`worker_concurrent_startup...`, `worker_mime_policy...`) is load-flaky in a
3.9 GB sandbox on `main` itself — each passes alone; it is not this phase's.

## Files

`src/js/TypedArray.cpp`, `tests/suites/1686-a-dataviews-length-answers-zero-when-out-of-bounds.cpp`

## Described in

ECMA-262 §25.3.3.4, §25.3.3.5, IsViewOutOfBounds (the 0-length NOTE);
[phase 1686](../phases/1686-a-dataviews-length-answers-zero-when-out-of-bounds.md)
