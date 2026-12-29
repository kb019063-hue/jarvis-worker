# A URL's live parameter list follows the query, not the argument

`url.search = "\ttest"` made `url.search` answer `?test` and
`url.searchParams.keys()` answer `["\ttest"]`. The list that `URLSearchParams`
exposes is the one the standard says is *refreshed* from the URL's query; Phase
1539 makes it so, and takes 36 rows out of the `url/` listing Phase 1457 had
written — under a word that described them wrongly.

## What the rows said, and what they meant

Phase 1457 vendored `url/` and listed what failed. Thirty-six of its rows were
put under `setter-no-strip-c0-control`, from `url/url-setters-stripping.any.js`,
and the word claims the setter keeps a control character. It does not:
`Url::set_search` (`src/net/UrlParser.cpp:1099`) clears the query, drops a leading
`?`, and runs the shared parser in the `Query` state, which removes U+0009,
U+000A and U+000D and percent-encodes the rest. Every property assertion in that
file passed before this phase and passes after it — 284 of its 320 subtests, with
36 failing.

The shape of the 36 was the diagnosis, and reading it would have named the defect
a phase earlier:

- **Only three of the five characters** the loop tries. U+0000 and U+001F fail
  nothing, because the query state encodes them and the list reads them back
  decoded; tab, CR and LF fail, because the query state *removes* them.
- **Only names ending `updates searchParams`** — never `Setting search with …`,
  the rows that read `url.search` and `url.href` back.
- 3 characters × leading/middle/trailing × obtained-before-or-after × `https` and
  `wpt++` = 36, exactly.

A row's word describes the subtest's cause, not the test file's subject. This one
was named from the file.

## The defect, in four lines

`Shared` is the live pair list plus the URL it belongs to, and the file has the two
halves of the standard's rule already written:

```cpp
// The list changed: the URL it belongs to follows.
void update_url(Shared& shared);
// The URL changed as a whole: the list is read from its query again.
void update_list(Shared& shared);
```

The constructor and the `href` setter call `update_list`. The `search` setter alone
did not — it re-parsed the argument it had been handed, and the comment on those
four lines said so in the first person:

```cpp
shared.url->set_search(input);
// The list is read from what was assigned, not from what the URL
// made of it.
if (!input.empty() && input[0] == '?') input.erase(0, 1);
shared.list = parse_urlencoded(input);
```

That is a shortcut written down, not a bug unnoticed. `update_list(shared)` replaces
it: the URL becomes the source of truth for its own list, as it already was for the
other two paths. The cases that fall out of that rather than being special-cased are
the ones worth naming — a leading `?` is taken off by `set_search` with the parser's
own rules, an assignment of the empty string clears `has_query` and so empties the
list with the query, and `"?"` leaves an empty query rather than no query.

`URLSearchParams` objects made on their own are untouched: their `Shared::url` is
`std::nullopt`, `update_list` dereferences it, and the new call sits in a setter that
only a URL object can reach. Standalone parsing keeps its own behaviour, which is a
different operation from the URL query state — `new URLSearchParams("\tx=1")` still
yields the name `"\tx"`, and serialises it `%09x=1`.

## Measured, on three trees

Nothing here was added to a quoted figure; `make wpt` was run on each tree.

| tree | subtests | listed | unlisted |
| :--- | :--- | ---: | ---: |
| `main` `0998aa3a3`, pin `f2b7b7add0`, fix absent | 19,006 / 20,137 | 1,131 | 0 |
| this head on that pin | 19,042 / 20,137 | 1,095 | 0 |
| `main` `fe1c678a4`, pin `9af3c02fff5c` | 19,612 / 20,800 | 1,188 | 0 |
| this head on that pin | 19,648 / 20,800 | 1,152 | 0 |
| `main` after Phase 1513 reads a `multipart` body back | 19,685 / 20,800 | 1,115 | 0 |
| **this head, same tree** | **19,721 / 20,800** | **1,079** | **0** |

`WPT_FLOOR` follows the last row. `url/` alone: **7,478 of 8,032 subtests in 31 files, 554 failing subtests in 496 rows**, and `url-setters-stripping.any.js` **320 of 320**.

The rows that matter for the fleet are the pairs: while this pull request
waited, Phase 1492 moved the corpus by 663 subtests and `url/` from 7,509 to 8,032 —
and my 36 did not move. `url/url-setters-stripping.any.js` is the same blob at
`9af3c02fff5c` as at `f2b7b7add0`, checked against the contents API rather than
inferred. A listed row is only as portable as the test file underneath it, and this
one's file did not change.

## Two figures in the family's own table

Re-deriving the table for this head found that the copy on `main` did not sum to
`url/`'s figure. Three rows are not this family's files:
`flex-negative-number-accepted` (5) and `flex-component-after-length-accepted` (3)
are on `css/css-flexbox/parsing/flex-invalid.html`, and
`normalize-descendants-after-siblings` (1) is on `dom/nodes/Node-normalize.html`.
They are still on `main` while this is written, and they stay out of the table here.

The other figure this page reported — `no-body-form-data` given as 73, which counted
the 3 rows belonging to `fetch/api/response` twice — went out of date underneath the
pull request, and the honest version is that it went out of date *upward*: Phase 1513
taught the engine to read a `multipart/form-data` body back, which removed all 73 rows,
so the double count no longer exists anywhere to be counted. With the three foreign rows
out, this family's table is eight words summing to **554**, which is what
`run_wpt.py --list-failures --filter url/` prints for this head, one line per failing
subtest. `expected-failures.txt` was never wrong — only the prose summary of it, which is
the part no check reads.

## What it is worth

36 subtests is not why this was worth a phase. Two things are:

1. **A listing is a claim about the engine, and it rots in a specific way.** The
   word was wrong for eleven days, and every reader who took it at face value would
   have gone to `src/net/UrlParser.cpp` to add stripping that already existed.
   `tests/wpt/README.md` keeps the paragraph so the next `url/` reader starts here.
2. **Chromium 158 is on the old side of this rule, and the change ships anyway.**
   Virel's trial of this head found the reference engine answering
   `url.search = "\ta=1&\nb=2\r"` with `[["\ta","1"],["\nb","2\r"]]` — parsed
   before stripping, exactly what the retired lines did — while the standard and
   `url-setters-stripping.any.js` want `[["a","1"],["b","2"]]`. The old shortcut was
   therefore a reasonable engine, not a slip; it goes because this repository is graded
   by WPT and by `docs/rules/landing.md`'s standing word that the standard leads where
   they differ. Both measures are queued for Lander, and
   [finding 1539](../findings/1539-the-word-named-the-test-file-not-the-cause.md) keeps
   the argument.
3. **A landed family is still a queue.** Phase 1457's job was to vendor and describe;
   the description was the point. Re-reading what it listed — not vendoring the next
   directory — is what turned 588 rows into a fixed rule. `docs/tasks/1440-…md` now
   says so, and names the hazard: a word is usually named after the test file.

## Described in

[`tests/wpt/README.md`](../../tests/wpt/README.md), under "### `url/`", which carries the retired
word and why it was wrong; [task 1440](../tasks/1440-the-rest-of-wpt-is-vendored-and-run-family-by-family.md),
whose page ROADMAP row 37 points at, and which took a paragraph of it as its own; and
[Phase 1440](1440-the-dom-events-family-is-vendored-run-and-measured.md), which vendored `url/`
and wrote the listing this phase re-read. Phase 1457 left no phase document of its own, so what
it measured is described in `tests/wpt/README.md` and not here.
