# `postMessage` takes `null` and an object as a transfer list, as Node does

**Still open.** Node v22.22.3 accepts `null` and an object as the transfer
argument of `MessagePort.prototype.postMessage` and of `Worker.prototype.postMessage`:
`port.postMessage({}, null)` and `port.postMessage({}, {})` do not throw, and
`{ length: 1, 0: 1 }`, `{ [Symbol.iterator]: 5 }`, and a function are all
accepted. This engine refuses `null` as `null is not iterable` and `{}` as
`[object Object] is not iterable`.

Found in Phase 813, which fixed the primitive case and left these as they were.

## Files

`src/js/DomWindowBindings.cpp` and `src/js/Worker.cpp` (`message_transfer_list`
and the guards of Phase 813). The window's `postMessage` shares the helper, and
Node has no window to measure it against.

## Described in

Node v22.22.3 (measured), Phase 813, `docs/phases/813-primitive-transfer-list-is-node-sentence.md`

## Note

Node's rule for an object is not measured in full: it does not read the
object's contents as a list, since `{ length: 1, 0: 1 }` is not refused for its
non-transferable entry. Measure before writing the fix.
