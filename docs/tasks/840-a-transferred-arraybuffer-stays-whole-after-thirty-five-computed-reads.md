# A transferred ArrayBuffer stays whole after a page that read thirty-five computed styles

Found while landing Phase 840, on the merged tree and on `origin/main` itself:
nothing to do with the zero length — a page that calls `getComputedStyle(…)`
on **thirty-five elements of one document** leaves a later suite's
`postMessage` transfer silently not detaching its ArrayBuffer.

**Done in Phase 897** ([phase](docs/phases/897-a-transfer-walk-roots-what-only-it-held.md),
[finding](docs/findings/897-a-collection-inside-a-transfer-walk-freed-what-only-it-held.md)):
the trip was a collection served inside the transfer list's walk, freeing
what only the walk held — its iterator, `next` and entries, and the peer
endpoint of the `MessageChannel` the port check asks for. The trace now marks
the peer, and `WalkRoots` roots the walks' locals (`src/js/JsOps.cpp`). The
pin is `tests/suites/897-a-collection-inside-a-transfer-walk-keeps-the-list.cpp`:
thirty-five computed reads, then a `MessagePort` transfer whose iterator arms
a collection mid-walk — it answered `no throw byteLength=8` before the fix
and `byteLength=0` after. Suite 851 is an ordinary suite again.

**The repro, corrected:** the scratch below must *load* the document —
`js.eval(html)` parses the markup as JavaScript (a SyntaxError), so the
"reads" throw TypeErrors and touch no style. Use `js.load_page(html)` (and
`js.notify_document_loaded()`), then one eval per element. The count is per
document, not per run: 35 reads over 20 elements pass; 35 reads of one value
over fewer elements pass; a second document in the same process resets it.

## Files

`src/js/JsOps.cpp`, `tests/suites/897-a-collection-inside-a-transfer-walk-keeps-the-list.cpp`,
`docs/phases/897-a-transfer-walk-roots-what-only-it-held.md`,
`docs/findings/897-a-collection-inside-a-transfer-walk-freed-what-only-it-held.md`

## Described in

`docs/phases/897-a-transfer-walk-roots-what-only-it-held.md`,
`docs/findings/897-a-collection-inside-a-transfer-walk-freed-what-only-it-held.md`

## Note

Reproduce with a scratch suite of your own that sorts before `851-`: at least
35 divs via `js.load_page`, 35 `getComputedStyle` reads (one eval each,
reading `.width`), then in a separate eval what suite 851's `outcomeOn` does —
`p.postMessage({}, list(ab))` — and assert the transfer itself. Before Phase
897 the iterator-shaped list answered `byteLength=8`; after it, `0`. Run
`make test` and watch 851 either way; it is no longer the canary.
