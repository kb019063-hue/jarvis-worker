# Uint8Array.prototype.toBase64 reads its options before the detached check

**`toBase64`'s spec order is: validate the receiver is a Uint8Array,
read and validate `alphabet` and `omitPadding`, and only then throw
if the buffer is detached.** The implementation calls `require_view`
first, and `require_view` throws on an out-of-bounds (detached) view
before any options are read — so an `alphabet` getter on a detached
receiver never fires, and a detached receiver with an *invalid*
alphabet reports the detached TypeError where the spec (and
Chromium 158, probed) report the alphabet one. The method body
already re-checks `is_out_of_bounds` after the options become reads;
that check is unreachable for the detached case because the helper
beat it to the throw. `setFromBase64` is the mirror image and must
not be "fixed" the same way: Chromium probed reads no options on a
detached receiver there either (getter stays 0), so its early
detached check is correct as-is. Measured on the pinned test262
(2e58f87d8350),
`built-ins/Uint8Array/prototype/toBase64/detached-buffer.js` (the one
failure in `built-ins/Uint8Array`): both halves — detach-in-getter
and already-detached with a counting getter — expect the getter to
have run exactly once before the TypeError.

## Files

`src/js/TypedArray.cpp` (the `toBase64` method; #1376 also names this
file for SharedArrayBuffer views — a different region)

## Described in

Phase 1666 / finding 1666; ECMA-262 §23.2.3.34
`Uint8Array.prototype.toBase64` (`ValidateUint8Array`, then options,
then the detached check); test262
`built-ins/Uint8Array/prototype/toBase64/detached-buffer.js` at the
pinned commit.
