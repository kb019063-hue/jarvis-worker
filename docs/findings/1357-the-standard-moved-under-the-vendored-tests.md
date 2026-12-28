# The standard moved under the vendored tests

This phase set out to fix the last behaviour row the encoding script tests
left, `euc-jp-restore`, and found that the row was not a defect: the copy of
web-platform-tests this repository pins is five days older than a change to
the Encoding Standard that removed the rule the row asserts. The row is gone
in Phase 1357 because the test stopped asking for it, and the one piece of
engine work the discovery did need is the *opposite* of what Phase 1337 had
done: an ISO-2022-JP mode no longer outlives a fatal throw.

## What the row said, and what happened when I worked it

`euc-jp-restore` was one subtest, `textdecoder-mistakes.any.js`'s *EUC-JP
JIS0212 state after a fatal streaming error*, and the copy here expected the
decoder's *restore byte* to lead the next `decode()`:

```js
const d = new TextDecoder('euc-jp', {fatal: true});
assert_throws_js(TypeError, () => d.decode(u(0x8f, 0xa2, 0x20), {stream: true}));
// The ASCII byte is restored to the input queue before the error is returned.
assert_equals(d.decode(u(0xa1, 0xa1)), ' \u3000');     // a space, then U+3000
```

That is what §11's restore step leaves in §7.2's I/O queue, and this engine's
decoders keep their queue inside the call — `ByteQueue` in
`src/net/TextEncoding.cpp` — so the byte died with the frame. The change was
built: an optional `std::string* restored` on every decoder and on both entry
points, `ByteQueue::report_restored()` draining its `pushed_` stack at each
of the 25 fatal returns, and `DecoderState::restore_bytes` in
`src/js/TextCodec.cpp` putting the bytes in front of the next chunk. It
compiled, and the subtest passed.

And six subtests that nobody had touched turned red:

```text
  encoding/textdecoder-mistakes.any.js: Sticky multibyte state: gbk
    FAIL: assert_equals: expected "@" but got ":@"
  …iso-2022-jp, gb18030, big5, shift_jis, euc-kr (the same shape)
```

Those are the `Sticky multibyte state` loops, and they pass a decoder a bad
vector in one one-shot `decode()` and then a plain `@` in the next, expecting
the decoder to have forgotten the byte the bad call restored. The engine now
remembered it. Both subtests live in one file, and they were asking for
opposite things — which is the mark of a file written against a rule that has
since been reversed.

## The two documents that moved

**The standard, 18 November 2026.**
[whatwg/encoding `7d2e3e08e1`](https://github.com/whatwg/encoding/commit/7d2e3e08e1),
*Reset TextDecoder when decode() throws* (closing issues 358 and 359), added
one step to §7.2: when the decoder returns an error under the `fatal` error
mode, `decode()` sets the decoder's *do not flush* to false before it throws.
The next call therefore takes step 1 — a new decoder, a new I/O queue, *BOM
seen* false — and continues nothing. The commit message says why: the output
up to the error is not returned, so continuing from there is not useful, and
implementations disagreed about what remained.

**The tests, 20 November 2026.**
[web-platform-tests `f0045110fe`](https://github.com/web-platform-tests/wpt/commit/f0045110fe),
same title, rewrote the two subtests that had been written against the older
rule. The EUC-JP one now reads:

```js
// The ASCII byte is restored to the input queue, but the decoder is reset when decode() throws.
assert_equals(d.decode(u(0xa1, 0xa1)), '\u3000');
```

and the ISO-2022-JP one turned round: after a throw it expects `'\x7E'` and
`'B'` where it had expected `'\u203E'` and `'\uFF82'`. It also added six
subtests to `textdecoder-fatal-streaming.any.js` (*streaming error discards the
remaining input* and *streaming error resets BOM handling*, for utf-8, utf-16le
and utf-16be).

## What this repository had

`tests/wpt/README.md` says the copy is web-platform-tests at
`f2b7b7add021b5f40e30c65dd348135058996249`, which is 13 November 2026 — two
days before the standard changed and a week before the tests did. So:

- the EUC-JP row was not a defect to fix; the newer file expects what `main`
  already answered (`'\u3000'`);
- Phase 1337's ISO-2022-JP work, *"an ISO-2022-JP mode survives a fatal
  throw"*, was measured against the old rule and is now wrong: the standard
  keeps no state across the throw, and the newer subtest says so. The
  task file for this area
  (`docs/tasks/textdecoder-and-textencoder-reach-script-and-the-decoder.md`)
  even recorded the older truth from Phase 194 — *"a fatal error resets the
  decoder, and ISO-2022-JP's escape mode no longer outlives the call it was
  set in"* — and Phase 1337 had turned that round to satisfy the stale file.

The runner could not notice: `MANIFEST.txt` checks every file against the blob
id of the pinned commit, and a file that is *exactly* the pinned copy passes
that check however old the pin is. Being unchanged is not being current.

## The readings

The engine reverted to `main` `1c0aa93` with the two files re-vendored, and the
same tree with the ISO-2022-JP mode-keeping removed, both through
`python3 tools/conformance/run_wpt.py --filter encoding --expectations` with an
empty list, so that every failing subtest prints:

```text
main:  Web Platform Tests: 3111/3113 subtests pass in 35 files; 0 fail as listed, 2 fail and are not listed
       (textdecoder-mistakes.any.js: fatal stream: iso-2022-jp, and the too-slow page's harness row)
after: Web Platform Tests: 3112/3113 subtests pass in 35 files; 0 fail as listed, 1 fail and are not listed
       (the too-slow page's harness row alone)
```

and the whole suite after the phase:

```text
before (main, the old copy): 10128/10384, 256 listed, 0 unlisted
after  (this branch):        10135/10390, 255 listed, 0 unlisted
```

The six subtests upstream added pass with no engine change at all — they
assert the rule `main` already had — and the seventh pass is `euc-jp-restore`,
which the newer file no longer asks for. The remaining line of the difference
is `fatal stream: iso-2022-jp`, which `main` failed (unlisted, because Phase
1337 had taken its row off the list when it made it pass against the old copy)
and which this phase mends by turning the engine back.

## What the phase changed, and what it did not

- Re-vendored `encoding/textdecoder-mistakes.any.js` and
  `encoding/textdecoder-fatal-streaming.any.js` at `f0045110fe`, with their
  blob ids in `MANIFEST.txt` and a line in its header saying so.
- Took `DecoderState::iso_mode_kept` back out of `src/js/TextCodec.cpp`:
  `restart_decoder()` clears `iso_mode` again, and the error path no longer
  carries the mode a throw died in.
- Did **not** carry restored bytes out of the decoders. `ByteQueue` and the
  decode functions are as `main` has them, and no `restored` parameter was
  added: under the standard of 18 November the queue is replaced at the start
  of the next call, so a byte carried out would be thrown away by the next
  call anyway — and, until it was, it made six other subtests fail.

The discarded change was real work (25 report sites, two signatures, one
`DecoderState` field) and it did make the old subtest pass; the table above is
what made it wrong. It is recorded here so that nobody re-derives it from
finding 1328's text, which still says the byte "is still to do".

## Open, and for whom

- **`too-slow-for-the-runner`** is the one row left: a speed boundary, not a
  behaviour one, and Phase 1328's write-up of it still stands.
- **Finding 1328's item 3 and finding 1337's ISO-2022-JP section** were both
  written against the copy of 13 November. They are history and stay as they
  are; this finding is the correction, and `tests/wpt/README.md` now says which
  files are later than the pin and why.
- **Another lane's pull request, #1348**, was open when this phase finished,
  doing the byte-carry this finding argues against, with its own Chromium
  measurements against the old copy. It was told in a comment what the two
  commits above say, so that the person can decide which of the two lands; its
  agent read the commits, checked them itself, and withdrew it.
- **Chromium 158 has not taken the change of 18 November**, so on the two
  ISO-2022-JP lines the standard and the reference browser part and `main` was
  the one that agreed with the browser. The landing session measured it
  (`docs/rules/landing.md`, "Where the standard leads": 8 lines, differing
  from the browser on `main` 2, with this change 4, LOST 2) and sent the phase
  back for that section's three conditions rather than for a mend. Conditions
  1 and 2 are in the phase doc — web-platform-tests run with both binaries asks
  the new answer, and the cost to a page is a mode it no longer starts in after
  a call whose output was discarded anyway. Condition 3 is the row in that
  section's table and a `.standard` beside the page: the person's word of
  23 December 2026, "take the standard", is the decision that row records, and
  `tests/dom/1357-iso2022jp-reset.html`, `.js` and `.standard` are the page, in
  the tree so that a trial asks its two lines and `tools/watch/compare.py` sets
  them apart by name. That is the third of the three conditions, and what the
  standard leads Chromium on here is two lines of a decoder's state after a
  call whose output was already gone.
