# The mode and the byte a decoder keeps

Four states the encoding suite's script tests read wrong, all four found by the
`.any.js` pages Phase 1328 vendored, and all four measured through the engine on
`main` `1c5fed9` before anything was changed.

## 1. The hold reached past the byte that ended the sequence

`pending_tail()` decided where a `{stream: true}` chunk stopped inside a
character by counting bytes, not by reading them. A chunk that ended inside a
four-byte UTF-8 sequence held *every* byte after the lead, including a byte that
no continuation could be. Per §11.1's UTF-8 decoder, that byte ends the sequence:
U+FFFD for the lead and its valid continuations, and then the byte is processed
as a new one — in the same call.

```js
const d = new TextDecoder();
d.decode(Uint8Array.of(0xF0, 0x9F), { stream: true });   // ""
d.decode(Uint8Array.of(0x41), { stream: true });         // main: ""  standard: "\uFFFDA"
```

The same shape held for the legacy two-byte encodings, where an out-of-range
trail byte is restored by the decoder and read again, and for a high surrogate
whose low half is not a low surrogate. `continues()` is now the continuation
grammar of each of those decoders, and the hold starts at the first byte that
does not continue.

## 2. GBK had no case in the hold at all

`TextDecoder('gbk')` is `EncodingId::Gbk`; `pending_tail()`'s switch had
`Gb18030` and no `Gbk`, so nothing was ever held for gbk and a lead byte was
decoded as an error as soon as its chunk ended:

```js
const d = new TextDecoder('gbk');
d.decode(Uint8Array.of(0x81), { stream: true });   // main: "\uFFFD"   standard: ""
d.decode(Uint8Array.of(0x82));                     // main: "\uFFFD"   standard: "\u4E97"
```

The case is gb18030's: `lead digit` puts the decoder in the four-byte form's
state whatever the gbk flag later refuses, which the second vector of the same
subtest checks — `A0 30 2B` split after two bytes must give `"\uFFFD0+"`, and
the digit has to survive.

## 3. The dictionary was converted before the buffer source

WebIDL converts a call's arguments left to right: the buffer source (a
reference), then the options dictionary. §7.2 then copies the bytes. Litebird
read `stream` first and copied after, so `textdecoder-arguments.any.js`'s
`get stream() { arr.buffer.transfer(0) }` was a `TypeError` instead of the empty
answer: the bytes were read from a view the getter had already detached.

## 4. ISO-2022-JP's mode did not survive the fatal throw

§7.2 clears "do not flush" before the `TypeError`, so the next `decode()` builds
a new decoder — but ISO-2022-JP's mode is the state the standard does not clear
with it, because an escape sequence governs the bytes that come after it even
across a failure. `decode_iso2022_jp()` only reported the mode it ended in at
end-of-queue, never on the error path, and `restart_decoder()` cleared the
field unconditionally. Now the error path reports the mode and
`DecoderState::iso_mode_kept` puts it back once, for the call after the throw.

```js
const d = new TextDecoder('iso-2022-jp', { fatal: true });
d.decode(Uint8Array.of(0x7E));                            // "\u007E"
d.decode(Uint8Array.of(0x1B, 0x28, 0x4A, 0xFF), { stream: true });  // throws
d.decode(Uint8Array.of(0x7E));                            // main: "\u007E"   standard: "\u203E"
```

## What it means

Every one of the four is about *state* rather than about a table: the bytes a
decoder holds between calls, the mode it keeps across a failure, and the order
in which it converts its arguments. The tables were checked byte for byte by
Phase 47's pages, and none of these four would be caught by them — which is what
the script half of the suite is for, and why its absence went unnoticed for so
long. Two of the seven subtests Phase 1328 listed are still listed: the EUC-JP
restored byte (the decoders' queue does not escape the call) and one page too
slow for the runner's wall clock.
