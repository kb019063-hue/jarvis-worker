# The encoding script tests find five decoder defects, and one page too slow to run

Phase 1328 vendored the encoding suite's `.any.js` script tests and taught the
WPT runner to make a page of one (see
[`docs/phases/1328-the-wpt-runner-runs-any-js.md`](../phases/1328-the-wpt-runner-runs-any-js.md)).
560 subtests came with them; 553 pass and these 7 do not. Each was measured
here, with a page run by `build/litebird` (the engine's own `--run-script`
path), not read off the test's expectation:

```text
Web Platform Tests: 10123/10384 subtests pass in 208 files; 261 fail as listed, 0 fail and are not listed
```

## 1. A byte that ends an incomplete UTF-8 sequence waits for the stream to end

`textdecoder-eof.any.js`, *TextDecoder end-of-queue handling using stream:
true*; `textdecoder-mistakes.any.js`, *stream: utf-8*. Two subtests, word
`streaming-reprocess`.

```js
const d = new TextDecoder();
d.decode(Uint8Array.of(0xF0, 0x9F), { stream: true });   // "" — right
d.decode(Uint8Array.of(0x41), { stream: true });         // "" — the standard says "\uFFFDA"
d.decode();                                              // "\uFFFDA" — the bytes were kept
```

0x41 is not a continuation byte, so the standard's UTF-8 decoder emits U+FFFD
and puts 0x41 back in the queue, all inside the second call. Litebird holds
both until the stream ends: the decoder only re-examines the byte that broke
the sequence on the final `decode()`. (The same call without `{stream: true}`
is right, which is why only the streaming subtests fail.)

## 2. The argument conversion reads the view after the dictionary's getter has run

`textdecoder-arguments.any.js`, *TextDecoder decode() with array buffer
detached during arg conversion*. One subtest, word
`argument-conversion-order`.

```js
const arr = new Uint8Array(10000).fill(42);
const options = { get stream() { arr.buffer.transfer(0); return false; } };
new TextDecoder().decode(arr, options);
```

WebIDL converts the buffer source before the dictionary, so the bytes were
already taken and the answer is `""`. Litebird answers `TypeError: Failed to
execute 'decode' on 'TextDecoder': The provided value is not of type
'(ArrayBuffer or ArrayBufferView)'` — it reads the view after the getter ran,
where the view is detached.

## 3. EUC-JP's restored byte is dropped

`textdecoder-mistakes.any.js`, *EUC-JP JIS0212 state after a fatal streaming
error*. One subtest, word `euc-jp-restore`.

```js
const d = new TextDecoder('euc-jp', { fatal: true });
d.decode(Uint8Array.of(0x8F, 0xA2, 0x20), { stream: true }); // throws TypeError — right
d.decode(Uint8Array.of(0xA1, 0xA1));                        // "\u3000" — the standard says " \u3000"
```

The Encoding Standard's EUC-JP decoder has a *restore byte* step: the byte that
ended the bad JIS0212 sequence (0x20) leads the next call. Litebird's answer is
missing that byte and starts at 0xA1 0xA1.

## 4. GBK's streaming path does not hold a lead byte

`textdecoder-mistakes.any.js`, *stream: gbk*. One subtest, word
`gbk-streaming`.

```js
new TextDecoder('gbk').decode(Uint8Array.of(0x81, 0x82));                  // "\u4E97" — right
const d = new TextDecoder('gbk');
d.decode(Uint8Array.of(0x81), { stream: true });                            // "\uFFFD" — must be ""
d.decode(Uint8Array.of(0x82));                                             // "\uFFFD" — must be "\u4E97"
```

GBK's decoder is gb18030's with the four-byte form refused, and the same three
calls on `'gb18030'` answer `""` and `"\u4E97"`, so the lead byte is held on
that path and not on `gbk`'s. The two-byte table is right — one call decodes
the pair — so this is the streaming path, not the table.

## 5. A `fatal` ISO-2022-JP throw clears the decoder's state

`textdecoder-mistakes.any.js`, *fatal stream: iso-2022-jp*. One subtest, word
`iso-2022-jp-state-after-fatal`.

```js
const d = new TextDecoder('iso-2022-jp', { fatal: true });
d.decode(Uint8Array.of(0x7E));                                  // "\x7E" — ASCII state, right
d.decode(Uint8Array.of(0x1B, 0x28, 0x4A, 0xFF), { stream: true }); // throws — right
d.decode(Uint8Array.of(0x7E));                                  // "\x7E" — the standard says "\u203E"
```

ISO-2022-JP is the one decoder whose state the standard does not clear before
a streaming error is thrown, and `ESC ( J` has put it in Roman state, where
0x7E is U+203E. Litebird's Roman mapping is right — `new
TextDecoder('iso-2022-jp').decode(Uint8Array.of(0x1B, 0x28, 0x4A, 0x7E))` is
`"\u203E"` — and a loose decoder keeps its state across the same error
(`"\uFFFD\u203E"`). Only the decoder that throws has been reset, to ASCII.

## 6. A page with about two million assertions does not finish in a minute

`encodeInto-tail-unmodified.any.js`, the `(harness)` row, word
`too-slow-for-the-runner`. One subtest, and it calls `assert_equals` once for
every byte past `written`, which at its 70 prefix lengths is somewhere near
two million assertions. Measured here: the first 4 of the 70 prefix lengths
take 28 seconds (12.5 seconds for 2, 5.8 for 1), and the whole page had not
finished after 20 minutes, where the runner allows 60 seconds and the
sanitizer job 600. That is about half a millisecond for one `assert_equals` in
this engine's interpreter and harness — a speed boundary, not a behaviour one,
so the file is vendored and its timeout listed as the truth of the day.

## What became of them

Four of the five are fixed in Phase 1337
([`docs/phases/1337-four-decoder-states-the-script-tests-read-wrong.md`](../phases/1337-four-decoder-states-the-script-tests-read-wrong.md),
[finding 1337](1337-the-mode-and-the-byte-a-decoder-keeps.md)) and their lines
are no longer in `tests/wpt/expected-failures.txt`. Phase 1348 then fixed the
EUC-JP restored byte (1), preserving it across a fatal streaming throw; see
[phase 1348](../phases/1348-euc-jp-restores-the-byte-after-a-fatal-error.md).
Still open: the page too slow for the runner (1).

## What it means

Five of these are the decoder's own logic and not the tables: the tables were
already checked byte for byte by the pages that were vendored before this
(Phase 47), and every failing vector here decodes correctly in one call and
wrongly across two. That is the half of the Encoding Standard the script tests
exist for: the decoder's *state* — what it holds between calls, what it
restores after an error, and in what order it converts its arguments. At the
time of this measurement none had been fixed; all six lines stood in `tests/wpt/expected-failures.txt` with
their word, and a fix takes its line with it (the runner fails a listed
subtest that passes).
