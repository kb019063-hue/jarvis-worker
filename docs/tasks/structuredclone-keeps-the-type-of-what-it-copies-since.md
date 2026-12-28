# `structuredClone` keeps the type of what it copies since Phase 252

**`structuredClone` keeps the type of what it copies since Phase 252** ([`docs/phases/252-structured-clone-keeps-its-types.md`](docs/phases/252-structured-clone-keeps-its-types.md), finding 256): it was a walk over own enumerable properties, so a `Map` came back `{}` without `size` or `get`, and a `Set`, a `RegExp`, a typed array and an `ArrayBuffer` likewise; a transfer list was not read at all. It now switches on the type as HTML §2.7.6 does — `Map`/`Set` entries in order, `RegExp` pattern and canonical flags with `lastIndex` 0, bytes and geometry for `ArrayBuffer`/typed array/`DataView`, a transfer list that detaches the source — and the `seen` map keeps the graph's shape, so a view and its buffer clone to one buffer. Functions, host objects, Promises and the weak collections are a `DataCloneError`; a `Symbol` is a `TypeError`.

**Phase 605 ([`docs/phases/605-message-packets-carry-the-clone-set.md`](docs/phases/605-message-packets-carry-the-clone-set.md), [finding 605](docs/findings/605-the-packet-was-the-smaller-clone.md)) closed the message-path clause:** the neutral packet `js_write_structured_clone` builds — the one `Worker`, `MessagePort` and window `postMessage` send — carries the same set now (the keyed collections, `RegExp` with `lastIndex` 0, `Date`, the error fold of §2.7.4 step 18 with a non-enumerable own `message` and an own `cause`, `DOMException`, `ArrayBuffer`, and typed arrays and `DataView` over the one cloned buffer), every expected value Node v22.22.3's.

**Phase 635** ([notes](../phases/635-message-clone-array-holes.md), [finding](../findings/635-message-clone-array-holes.md)) preserves sparse array length, holes and own enumerable keys in the cross-agent message packet; the separate same-agent array defect is [tracked here](635-structured-clone-arrays-lose-length-and-properties.md).

**Phase 670** ([phase](../phases/670-structured-clone-validates-before-it-reads.md), [finding](../findings/670-a-failed-clone-left-its-transfer-sources-detached.md)) closed the two clauses this row used to name: a failed clone leaves its transfer sources attached, and both sinks answer the list refusals in Node v22.22.3's words. **Phase 828** ([phase](../phases/828-structured-clone-transfer-list-takes-a-port.md), [finding](../findings/828-a-port-moves-to-the-clone.md)) takes the port: a `MessagePort` in the transfer list moves its endpoint to the returned clone (the far end follows it both ways, the stale original answers nothing, a listed port the value never mentions is neutered with no successor), the list's port refusals are the message path's sentences, and the option-conversion TypeErrors take Node's exact words (`Options cannot be converted to a dictionary`, `transfer in Options can not be converted to sequence.`, `Value is not an object`). The message path's own transfer list is Phase 640's

## Files

`src/js/BuiltinsObject.cpp` (`structured_clone`, the transfer list), `src/js/BuiltinsCollections.cpp`, `src/js/BuiltinsRegExp.cpp`, `src/js/TypedArray.cpp`, `tests/suites/252-structured-clone-keeps-its-types.cpp`

## Described in

`docs/phases/252-structured-clone-keeps-its-types.md`, `docs/findings/256-structured-clone-flattened-every-type.md`

## Note

Node v22.22.3 is the oracle for every case in the suite; the message path's transfer list is Phase 640's
