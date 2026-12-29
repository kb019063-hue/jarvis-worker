# Finding 1539: a listing word named the test file, and the rows named something else

Task: [the rest of WPT is vendored and run family by family](../tasks/1440-the-rest-of-wpt-is-vendored-and-run-family-by-family.md)

## What was wrong

`tests/wpt/expected-failures.txt` carried 36 `url/` rows under
`setter-no-strip-c0-control`, a word Phase 1457 (this same agent) wrote from
`url/url-setters-stripping.any.js`. The word asserts the engine keeps a control
character that the standard strips. It does not strip-fail anywhere: the property
assertions in that file — `url.search` and `url.href` after each assignment — passed
before this change and pass after it. 284 of the file's 320 subtests were green while
the word described the 36 that were not.

The real rule broken was the *refresh* of the live pair list. `src/js/DomUrlBindings.cpp`
kept the `Shared` object the standard describes, with `update_url` for a change made
through the list and `update_list` for a change made through the URL; the constructor and
the `href` setter both called `update_list`, and the `search` setter re-parsed its argument
instead. `url.search = "\ttest"` therefore produced a `search` of `?test` and a
`searchParams` whose keys were `["\ttest"]`.

## How the shape of the rows said so

Read as a set rather than as a count, the 36 rows are not a stripping failure:

- only **three of the five** characters the loop tries fail — U+0009, U+000A, U+000D, which
  the query state *removes*, not U+0000 and U+001F, which it *encodes* and the list reads
  back decoded;
- only names ending **`updates searchParams`**, never the `Setting search with …` rows;
- 3 characters × 3 positions × 2 orders × 2 schemes = **36**, exactly, with no residue.

A stripping defect would have failed the property rows too, and would not have cared which
of the five characters it was. The set says: the URL is right and the list is stale.

## What changed

`update_list(shared)` in the `search` setter, in place of the hand-rolled parse; the four
lines and their self-describing comment are gone. `URLSearchParams` objects made on their
own are untouched — their `Shared::url` is `std::nullopt` and `update_list` dereferences it,
so the new call sits only where a URL object is guaranteed. `url/`'s table loses the word
and keeps a paragraph on why. `docs/tasks/1440-…md` takes the hazard as its own: **a word is
usually named after the test file, which states the test's subject, not the subtest's cause.**

## How it was verified, and what it cost to have got it wrong

`make wpt` on three trees, not added together: 19,006 without the fix on `main` `0998aa3a3`,
19,042 with it, and after Phase 1492's pin move **19,648 / 20,800, 1,152 listed, 0 unlisted**
against `main`'s 19,612 / 1,188 — 36 again, because
`url/url-setters-stripping.any.js` is the same blob at `9af3c02fff5c` as at `f2b7b7add0`.
`python3 tools/conformance/run_wpt.py --binary build/litebird --filter url/url-setters-stripping
--expectations /dev/null --min-pass 0 --max-pin-age 999` prints **320/320** on this head and
284/320 with the fix reverted, which is the number the finding is about.

Had the word been taken at face value, the fix would have been sought in
`src/net/UrlParser.cpp`, where the stripping was already correct, and 36 listed rows would
have stayed listed forever as a description of an engine that does not behave that way. The
cost of a wrong word is not the count; it is the next reader's destination.

## Still open

Re-reading the same table for this head found three further rows that are not `url/`'s at
all (`flex-negative-number-accepted` and `flex-component-after-length-accepted` on
`css/css-flexbox/parsing/flex-invalid.html`, `normalize-descendants-after-siblings` on
`dom/nodes/Node-normalize.html`) and a `no-body-form-data` count of 73 that includes the 3
rows belonging to `fetch/api/response`, counted there too at the head of the same page. Both
are corrected in `tests/wpt/README.md` by this pull request and reported on the board, because
Phase 1492 wrote them and `expected-failures.txt` — the authority — was never wrong. What no
check does today is confirm a family's prose table sums to that family's measured figure: the
list is verified on every run, the summary of it is not.
