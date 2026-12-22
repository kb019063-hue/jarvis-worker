# EUC-JP lost a byte restored before a throw

## What was wrong

Finding 1328 item 3 recorded a fatal EUC-JP streaming decode of `8F A2 20`:
`20` is restored to the input queue before the error is returned, but the
engine discarded the queue, so the next decode omitted the space. The same
handler restoration applies to other bad EUC-JP lead sequences and ASCII
bytes, not just JIS0212 and space.

## What changed

Phase 1348 returns the restored ASCII byte out of the local decoder queue and
holds it separately across a streaming fatal reset. It is prepended once to
the next call; unread bytes and pending tails from the failed call are not
kept. A one-shot failure does not retain it, and replacement mode remains
within the current call.

## Verification

`make -j2 -l1 suite SUITE=tests/suites/1348-euc-jp-restores-byte-after-fatal-stream.cpp`
passes; the focused WPT `encoding/textdecoder-mistakes.any.js` was 105/108
before #1337 landed, with its EUC-JP restoration subtest passing. After the
merge, full WPT is 10,129/10,384 with 255 failures listed. The 547-reading Chromium trial
mended 145 readings and lost none; see [phase 1348](../phases/1348-euc-jp-restores-the-byte-after-a-fatal-error.md).

## Still open

Restoration after fatal errors in other encodings is not changed here. Other encoding-script decoder defects were fixed in #1337; the slow page
remains tracked in finding 1328.
