# A transferred ArrayBuffer stays whole after a page that read thirty-five computed styles

Found while landing Phase 840, on the merged tree and on `origin/main` itself:
nothing to do with the zero length — a page that calls `getComputedStyle(…)`
on **thirty-five elements of one document** leaves a later suite's
`postMessage` transfer silently not detaching its ArrayBuffer.

## What is seen

Suite 851 (`a_malformed_iterator_in_a_transfer_list_is_refused`) passes on a
whole run of `make test` — until some earlier suite reads the computed style
of thirty-five distinct elements of one document. Then one of 851's checks
answers wrong (`ab.byteLength` stays 8 where the transfer should have emptied
it; on one run the iterator-receiver check failed instead). Thirty-four
elements are safe; the count is per document, not per run.

## A minimal repro (temporary suite file, sorts before `851-`)

```cpp
TEST(a_scratch_snapshot_threshold_probe) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    std::string html = "<!DOCTYPE html><html><body>";
    for (int i = 0; i < 35; ++i) html += "<div></div>";
    html += "</body></html>";
    js.eval(html);
    js.notify_document_loaded();
    for (int i = 0; i < 35; ++i) {
        std::string script = "getComputedStyle(document.querySelectorAll('div')[" + std::to_string(i) + "]).width";
        assert(!js.eval(script).to_string().empty());
    }
}
```

Save as `tests/suites/844-scratch-snapshot-threshold.cpp` (any name sorting
before `851-`), run `make test`, watch 851 fail. Delete the file afterwards.
This fails on a clean `origin/main` checkout — the repro carries no Phase 840
code. 20 elements, or 35 reads over 20 elements, or 35 reads of one value over
fewer elements, all pass.

## What is left

Find what a computed-style read leaves behind that a later
`postMessage` transfer walk then trips over (the transfer's ArrayBuffer is
never detached — `array_buffer_transfer` in `src/js/JsOps.cpp` runs over
`sources` whose items no longer resolve to the live buffer, or the walk sees
an aliased `item.identity()`), fix it, and pin it: a suite that reads
thirty-five computed styles in one page and then transfers an ArrayBuffer on
a `MessagePort` in the same process. Suite 851 is the canary until then.

Phase 840's own suite dodges the trip point by keeping each of its two
documents below thirty-five reads (`tests/suites/840-a-zero-length-is-read-back-0px.cpp`).
