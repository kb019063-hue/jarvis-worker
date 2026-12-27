# The standard moved under the vendored tests

Phase 1328 vendored `encoding/*.any.js` at web-platform-tests
`f2b7b7add021b5f40e30c65dd348135058996249` (13 November 2026) and Phase 1337
fixed four of the seven subtests that failed. This phase was to fix the fifth
behaviour row, `euc-jp-restore`, and found that the copy was out of date
instead: the Encoding Standard made a `decode()` that throws reset the decoder
on 18 November 2026, web-platform-tests rewrote the two subtests that had been
written against the older rule on the 20th, and this directory was still
holding the engine to the older rule. So the phase re-vendors those two files
and takes back the one engine change that the older rule had asked for.

## What was wrong

Not the engine. `tests/wpt/README.md` says which commit the copy comes from and
`MANIFEST.txt` checks every file against it, but neither says how old that
commit is: a directory that is exactly the pinned copy passes the check however
far the standard has moved since. Five days was enough for two documents to
change under it.

**§7.2 gained a step.** [whatwg/encoding `7d2e3e08e1`](https://github.com/whatwg/encoding/commit/7d2e3e08e1),
*Reset TextDecoder when decode() throws*, 18 November 2026, closing issues 358
and 359: when the decoder returns an error under the `fatal` error mode,
`decode()` sets *do not flush* to false before it throws, so the next call
takes §7.2's first step — a new decoder, a new I/O queue, *BOM seen* false —
and continues nothing. The output up to the error was never returned, so
continuing from there is not useful, and implementations disagreed about what
remained.

**The two subtests were rewritten.**
[web-platform-tests `f0045110fe`](https://github.com/web-platform-tests/wpt/commit/f0045110fe),
20 November 2026, same title. `textdecoder-mistakes.any.js`'s *EUC-JP JIS0212
state after a fatal streaming error* now expects `"\u3000"` where it expected
`" \u3000"` — the restored byte is gone with the reset — and its *fatal stream:
iso-2022-jp* test expects `"\x7E"` and `"B"` where it expected `"\u203E"` and
`"\uFF82"`. `textdecoder-fatal-streaming.any.js` gained six subtests, two each
for utf-8, utf-16le and utf-16be: a streaming error discards the remaining
input, and a streaming error resets BOM handling.

Finding 1357 has the measurements, including the seven `Sticky multibyte
state` subtests that turned red when the byte *was* carried, and the two
commits above.

## What changed

`src/js/TextCodec.cpp`: `DecoderState::iso_mode_kept` is gone, and with it the
two lines that saved the mode an ISO-2022-JP throw died in and put it back for
the next call. `restart_decoder()` clears `iso_mode` again, which is what it
did before Phase 1337 and what §7.2 says now.

`tests/wpt/encoding/textdecoder-mistakes.any.js` and
`tests/wpt/encoding/textdecoder-fatal-streaming.any.js` are upstream's of
`f0045110fe`, unchanged, with their blob ids in `tests/wpt/MANIFEST.txt` and a
line in its header naming the later commit. Six subtests are new; two
expectations are reversed; nothing else in either file differs.

`tests/suites/1337-a-decoder-keeps-its-state-across-a-fatal-throw.cpp`: the
ISO-2022-JP block now asserts the newer file's answers (`U+007E|TypeError|
U+007E`, and the katakana pair), with a comment saying which phase turned it
round and why.

Nothing was added to `src/net/TextEncoding.cpp` or the header: the
`std::string* restored` parameter set built for `euc-jp-restore` (25 report
sites in `ByteQueue`, both entry points, one `DecoderState` field) was dropped
when the readings said the byte must not be carried.

## How it was verified

`tests/suites/1357-a-throw-resets-the-decoder.cpp` — one suite, six blocks: the
EUC-JP subtest's own sequence, the Roman and katakana ISO-2022-JP cases, the
BOM seen across a throw, and three controls that a restored byte is still
reprocessed *inside* the call that restored it:

```text
$ make -j2 suite SUITE=tests/suites/1357-a-throw-resets-the-decoder.cpp
Running test: a_throw_resets_the_decoder... PASSED
```

Reverted to `main`'s `src/js/TextCodec.cpp` (`git checkout origin/main --
src/js/TextCodec.cpp`) the same suite fails at the Roman block:

```text
test_suite: ./tests/suites/1357-a-throw-resets-the-decoder.cpp:44: …
Assertion `… == "U+007E|TypeError|U+007E"' failed.
one_suite: a_throw_resets_the_decoder ended on signal 6
```

The WPT runner, with the two files re-vendored and an empty expectations file so
every failing subtest prints:

```text
main's engine: 3111/3113 subtests pass in 35 files; 2 fail and are not listed
this branch:   3112/3113 subtests pass in 35 files; 1 fail and are not listed
```

(`--filter encoding`; the one failure both times is the too-slow page's harness
row.) The whole suite, before and after:

```text
before: Web Platform Tests: 10128/10384 subtests pass in 208 files; 256 fail as listed, 0 fail and are not listed
after:  Web Platform Tests: 10135/10390 subtests pass in 208 files; 255 fail as listed, 0 fail and are not listed
```

The `euc-jp-restore` line left `expected-failures.txt` because the subtest
passes now, and `WPT_FLOOR` went from 10,128 to 10,135. `make -j2 test` has
every suite it had plus this one: 1,194 suites, and 114 cross-origin checks.
The rest of the set passes unchanged — `make conformance` 1,973/1,973,
`make js-conformance` 1,201/1,203, `make dom-conformance` 678/678,
`make url-conformance` 1,188/1,188, `make xml-conformance` 1,718/1,718,
`make diff-trees` (1,500 trees, 0 differ) and `make diff-xml` (4,000 documents,
3,000 round trips). `make fuzz` needs the sanitizer binary, which is CI's.

## Where the standard leads the browser

Chromium 158 has not taken the change of 18 November, so on these two lines the
standard and the reference browser part: Chromium keeps the ISO-2022-JP mode
across a throw, and `main` agreed with it. The landing session measured that
(`docs/rules/landing.md`, "Where the standard leads") and sent the phase back
for the decision: 8 lines, differing from the browser on `main` 2 and with this
change 4, mended 0 and **LOST 2** — the two ISO-2022-JP cases below. The three
conditions of that section, in the order it gives them:

**1. The standard is settled, and something other than this engine says what it
asks.** The rule was added to the standard by
[whatwg/encoding `7d2e3e08e1`](https://github.com/whatwg/encoding/commit/7d2e3e08e1)
on 18 November 2026, closing issues 358 and 359, and it is in the December 2026
Review Draft (`f250f23fc0`, 21 December). The second measure is web-platform-tests
run with **both binaries**, which is the measure that section names first:

```text
                          main 1c0aa93's engine   this branch
textdecoder-mistakes.any.js        107/108            108/108
  fatal stream: iso-2022-jp          FAIL   expected "~" but got "‾"
textdecoder-fatal-streaming.any.js    8/8                8/8
```

So the two lines the browser loses are the two lines upstream's own test asks
the other way round, and every other subtest of the two re-vendored files passes
on both builds — the change moves nothing else.

**2. It is not risky for a page.** What it costs a page that relied on the old
rule: a page that decodes again after a `fatal` `ISO-2022-JP` `decode()` threw
used to start in the mode it died in, and now starts in ASCII, so `0x7E` is
`"~"` rather than `"‾"` and `0x42` is `"B"` rather than `"ヂ"`. Nothing a reader
sees gets worse: the output of the call that threw was never returned, and the
standard's reset is for exactly that reason ("continuing from there is not
useful"). No script runs twice; no other state — the held bytes, the BOM seen —
changes by this phase, because §7.2 already reset those.

**3. How we test stays whole.** The lines need a pattern in the list in
`docs/rules/landing.md` and a `NAME.standard` file beside the page that asks
them, so `tools/watch/compare.py` counts them neither lost nor mended. Two
patterns name exactly these two questions and nothing else:

```text
^ISO-2022-JP, .ESC \( J. and 0xFF in one .\{stream: true\}. chunk, then 0x7E$
^ISO-2022-JP, .ESC \( I. and 0xFF in one .\{stream: true\}. chunk, then 0x42$
```

The landing session measured the loss and sent the phase back for the decision,
and the **person's word of 23 December 2026 was "take the standard"**, so the
row is in that table (#1357, "the person's word 23 December") and the page is
in the tree — `tests/dom/1357-iso2022jp-reset.html`, `.js` and `.standard` — so
a trial runs it as it runs any page, and the two lines come out set apart by
name rather than counted lost. The page's lines, from this head and from a
build of `main`'s `src/js/TextCodec.cpp` on the same tree:

```text
ESC ( J and 0xFF in one {stream: true} chunk, then 0x7E => U+007E|TypeError|U+007E   (main: |U+203E)
ESC ( I and 0xFF in one {stream: true} chunk, then 0x42 => U+0042|TypeError|U+0042   (main: |U+FF82)
```

What the page also asserts, unchanged on both builds: Roman maps `0x7E` to
U+203E and katakana `0x42` to U+FF82, so the modes themselves were not touched,
and EUC-JP reads `"\u3000"` after its fatal streaming throw, which is the row
this phase took off `expected-failures.txt`.

## What is still open

**One page too slow for the runner** (`too-slow-for-the-runner`):
`encodeInto-tail-unmodified.any.js` makes about two million `assert_equals`
calls in one test, about half a millisecond each here, and does not finish in
the runner's 60 seconds. It is a speed boundary, not a behaviour one, and
Phase 1328's write-up of it still stands.

**A pinned copy can be stale without saying so.** The runner's manifest check
fails an *edited* test, not an *old* one, and this directory had no note of how
far its pin was from upstream's tree. `tests/wpt/README.md`'s "When to
re-vendor" section now has this phase as its first worked example, but nothing
in `make wpt` compares the pin with upstream. A check that reports how many
files upstream has changed since the pin — no network needed if the pin's date
is recorded — would have caught this before Phase 1337 measured against it,
and it is a task of its own now:
[`docs/tasks/1357-a-vendored-copy-of-the-tests-can-be-older-than-the-standard.md`](../../docs/tasks/1357-a-vendored-copy-of-the-tests-can-be-older-than-the-standard.md),
with a row in `AGENTS.md`'s table under the encoding one.
