# Four decoder states the encoding script tests read wrong

Phase 1328 vendored `encoding/*.any.js` and taught the WPT runner to make pages
of them. Seven subtests failed; each was measured through the engine and
written up in finding 1328. This phase fixes four of the five defects behind
them, and takes their five lines out of `expected-failures.txt`.

## What was wrong

**A byte that ends an incomplete character was held with it.** `pending_tail()`
in `src/js/TextCodec.cpp` walks a chunk and holds the trailing bytes a
`{stream: true}` decode must keep — but it held *every* trailing byte of an
incomplete sequence, including one the decoder would have rejected. So
`d.decode(Uint8Array.of(0xF0, 0x9F), {stream: true})` (rightly `""`) followed by
`d.decode(Uint8Array.of(0x41), {stream: true})` answered `""` where the standard
answers `"\uFFFDA"`: 0x41 is not a continuation byte, so the decoder emits
U+FFFD and reprocesses it, inside that call.

**GBK did not hold a lead byte.** `pending_tail()` had a case for `Gb18030` and
none for `Gbk`, although `TextDecoder('gbk')` is `EncodingId::Gbk`. A chunk that
ended on a lead byte was therefore decoded on the spot and reported an error:
`"\uFFFD"` where the answer is `""`, and `"\uFFFD"` again for the byte that
completed the pair, where it is `"\u4E97"`. `gb18030` streamed the same two
bytes correctly. The gbk case is gb18030's, minus nothing: `lead digit` is the
four-byte form's first two bytes and the decoder is in that state whatever the
gbk flag refuses later.

**The options dictionary was read before the buffer source.** `decode(input,
options)` read `options.stream` first, and only then took a copy of the bytes.
`textdecoder-arguments.any.js` passes a `stream` getter that detaches the view:
WebIDL converts the buffer source first (a reference — a view detached *then* is
a `TypeError`), the dictionary second (the getter detaches it), and §7.2 copies
the bytes third, so the answer is `""`. Litebird threw
`TypeError: The provided value is not of type '(ArrayBuffer or ArrayBufferView)'`,
having looked at the view after the getter had run.

**A `fatal` ISO-2022-JP throw cleared the decoder's mode.** §7.2 clears "do not
flush" before the `TypeError` and the next call starts a new decoder — but
ISO-2022-JP's mode is the one piece of state the standard keeps with it, because
the escape sequence that set it still governs the bytes after it. After
`ESC ( J` and a byte that throws in stream mode, `decode(Uint8Array.of(0x7E))`
must be `"\u203E"`; Litebird answered `"\u007E"`, the fresh decoder's ASCII.

## What changed

`src/js/TextCodec.cpp`:

- `continues()` — one function for the continuation grammars of §11's decoders
  (UTF-8 with its overlong, surrogate and range rules; gb18030/gbk two- and
  four-byte; Big5, Shift_JIS, EUC-KR, EUC-JP) — and `pending_tail()` uses it:
  a byte that cannot continue the character ends it, so the hold starts there
  and the decoder sees the byte that ended the sequence in the same call. A
  high surrogate whose low half is present but is not a low surrogate is the
  same case, and is handled the same way.
- `Gb18030`'s case in `pending_tail()` is `Gbk`'s too.
- `decode()` converts the buffer source first (a reference: a value that is not
  one, or a view already detached, is the `TypeError` it always was), reads the
  options dictionary second, and copies the bytes third — where a getter that
  detached the view leaves it with none.
- The ISO-2022-JP mode a chunk died in is reported by `decode_iso2022_jp()` on
  its error path, and `DecoderState::iso_mode_kept` carries it across the
  restart that follows the throw, once.

`src/net/TextEncoding.cpp`: the `mode_out` report in `emit_error()`.

## How it was verified

`tests/suites/1337-a-decoder-keeps-its-state-across-a-fatal-throw.cpp` — one
suite, six blocks, every string the one the vendored subtest asks for:

```text
$ make -j2 suite SUITE=tests/suites/1337-a-decoder-keeps-its-state-across-a-fatal-throw.cpp
Running test: a_decoder_keeps_its_state_across_a_fatal_throw... PASSED
```

Reverted to `main` (`git checkout origin/main -- src/js/TextCodec.cpp
src/net/TextEncoding.cpp`) the same suite fails, and names the block.

`make wpt`, before and after:

```text
before: Web Platform Tests: 10123/10384 subtests pass in 208 files; 261 fail as listed, 0 fail and are not listed
after:  Web Platform Tests: 10128/10384 subtests pass in 208 files; 256 fail as listed, 0 fail and are not listed
```

Five lines left `expected-failures.txt` (`argument-conversion-order`,
`gbk-streaming`, `iso-2022-jp-state-after-fatal` and two `streaming-reprocess`)
and `WPT_FLOOR` went from 10,123 to 10,128. `make -j2 test` has every suite it
had plus this one, and the four defects were each confirmed against the engine
on their own before the phase changed anything — the reproductions in finding
1328 are those measurements.

## What is still open

**The EUC-JP restored byte** (`euc-jp-restore`, one subtest). The EUC-JP
decoder's JIS0212 path restores the byte that ended a bad sequence to its I/O
queue and then errors; on a `fatal` throw that byte is in the queue §7.2 keeps,
so the next `decode()` must start with it. This engine's decoders keep their
input queue inside the call (`ByteQueue` in `src/net/TextEncoding.cpp`) and
throw the rest away with it, so the byte is lost. Carrying it out means the
decode functions reporting the bytes they restored, for every decoder that
restores one, and is a change of their contract rather than a line.

**One page too slow for the runner** (`too-slow-for-the-runner`):
`encodeInto-tail-unmodified.any.js` makes about two million `assert_equals`
calls in one test, about half a millisecond each here, and does not finish in
the runner's 60 seconds. It is a speed boundary, not a behaviour one.
