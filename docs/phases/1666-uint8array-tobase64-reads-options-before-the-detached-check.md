# Uint8Array.prototype.toBase64 reads its options before the detached check

**Phase 1666** moves `toBase64`'s detached-buffer throw to where
§23.2.3.34 puts it: after the options. The method validated its
receiver through `require_view`, which throws on a detached or
out-of-bounds view — before `alphabet` or `omitPadding` were read —
even though the method body already re-checked `is_out_of_bounds`
after those reads. A detached receiver's counting `alphabet` getter
therefore stayed at 0, and a detached receiver with an invalid
alphabet reported the detachment instead of the alphabet. Pinned
test262's `detached-buffer.js` (the only `built-ins/Uint8Array`
failure) counts exactly that getter. Chromium 158 probed: alphabet
and `omitPadding` reads both precede the detached TypeError, an
invalid alphabet wins over detachment, and a wrong receiver reads
nothing — all now matched. `setFromBase64` is the mirror image and
deliberately unchanged: Chromium reads no options on a detached
receiver there either (getter stays 0, probed), so its early check
is correct. The suite is
[`tests/suites/1666-uint8array-tobase64-reads-options-before-the-detached-check.cpp`](../../tests/suites/1666-uint8array-tobase64-reads-options-before-the-detached-check.cpp).

## What changed

In `src/js/TypedArray.cpp`, the `toBase64` method only: `view_of`
replaces `require_view`, with the same two refusal sentences spelled
out (not a typed array; not a Uint8Array) — `ValidateUint8Array`
checks slot and element type here, and the detached check that
follows the options reads was already in the body and now gets to
run for detached receivers too.

## Verification

- Pinned test262 (2e58f87d8350): `built-ins/Uint8Array` fully passes
  (was 1 failure); Uint8Array + TypedArray together 1516/1523, the
  remaining 7 being SharedArrayBuffer cases (#1376's row). Graded
  set unchanged (directory outside it).
- Chromium 158 differential probe: detached+getter, detach-in-
  getter, detached+omitPadding getter, wrong receiver, bad alphabet
  on detached, setFromBase64 both orders — identical answers after
  the fix; ordinary output (`QUI=`, base64url, omitPadding)
  unchanged.
- Suites 1666, 508, 981, 802 pass alone; `make test` subject to the
  sandbox's rotating worker-startup flake (passes alone on this
  tree, left for CI as in Phases 1620/1647).
