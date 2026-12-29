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

`make wpt` on every tree it landed on, never added together: 19,006 without the fix on
`main` `0998aa3a3`, 19,042 with it; **19,648** after Phase 1492 moved the pin (`main`
read 19,612 there); and **19,721 / 20,800 with 1,079 listed and 0 unlisted** on `main`
after Phase 1513's `formData()` reader, where `main` reads 19,685 / 1,115. **36 again,
every time**, because `url/url-setters-stripping.any.js` is the same blob at
`9af3c02fff5c` as at `f2b7b7add0`.

    python3 tools/conformance/run_wpt.py --binary build/litebird \
      --filter url/url-setters-stripping --expectations /dev/null \
      --min-pass 0 --max-pin-age 999

prints **320/320** on this head and 284/320 with the fix reverted, which is the number
the finding is about, and it is the command anyone can run.

## Where the reference engine disagrees, and why this still ships

Virel trialed this head against **Chromium 158.0.0** on 29 December and the
reference engine is the one that fails: for `url.search = "\ta=1&\nb=2\r"` it
answers `searchParams` as `[["\ta","1"],["\nb","2\r"]]` — parsed from the
argument before the query state removed anything, which is precisely what the four
retired lines in `src/js/DomUrlBindings.cpp` did. The standard and its own suite
answer `[["a","1"],["b","2"]]`, which is what this head now does, and
`url-setters-stripping.any.js` goes 284/320 → 320/320 with it.

So the old shortcut was not invented: it matched a shipping engine, and that is
worth saying plainly rather than pretending the code was simply wrong. It still
goes, on the standing word about exactly this case — *"we are not copying chromium
exactly so some part will differ… so think about it"* (`docs/rules/landing.md`,
"Where the standard leads", the person, 11 December 2026). The thinking here: the
suite this repository is measured by is WPT's, `WPT_FLOOR` counts it, and a listing
word that describes the standard while the code matches Chromium would mislead the
next reader twice over — once about the cause, once about which side is intended.
Both figures are queued for Lander rather than settled by this phase.

## Still open

Re-reading the same table found three further rows that are not `url/`'s at all
(`flex-negative-number-accepted` and `flex-component-after-length-accepted` on
`css/css-flexbox/parsing/flex-invalid.html`, `normalize-descendants-after-siblings` on
`dom/nodes/Node-normalize.html`). They are still on `main` as this lands, and this pull
request drops them from the family's table. A second figure this finding reported — that
`no-body-form-data` was double counted between `url/` and `fetch/api/response` — was made
moot by Phase 1513 rather than by anything here: `formData()` now reads a body back, and all
73 rows left the list. That is the luckiest kind of being wrong, and it is still worth
recording, because it was true when it was written.

What no check does today is confirm that a family's prose table sums to that family's
measured figure. The list file is verified on every run; the summary of it is not, and this
phase found the summary wrong in two of its rows on two successive trees. A `--check-tables`
over `tests/wpt/README.md` would have caught both, and it is a smaller thing to write than to
rediscover.
