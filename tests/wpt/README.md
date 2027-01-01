# Web Platform Tests

A part of [web-platform-tests](https://github.com/web-platform-tests/wpt), the
tests the browsers share and the standards are written against, run in
Litebird with the tests' own harness (`resources/testharness.js`, the real
one).

The other DOM corpus, `tests/dom-conformance/`, records what jsdom answers.
jsdom is a careful implementation and it is not the standard: its XML
serializer, for one, follows a text the standard has since changed. These
tests are the other witness. The first run of them here found things 607
jsdom-recorded cases had not: `getAttribute('xlink:href')` was null on every
inline `<svg>` the HTML parser read, a doctype a script inserted was not the
document's `doctype`, and `lookupNamespaceURI('xml')` answered for a node that
has no namespaces.

```bash
make wpt                                                   # the scoreboard
python3 tools/conformance/run_wpt.py --show 20             # with the failures that are not listed
python3 tools/conformance/run_wpt.py --filter XMLSerializer
python3 tools/conformance/run_wpt.py --list-failures       # every failure, in the form of the list
python3 tools/conformance/run_wpt.py --self-test           # what a .any.js test becomes, on fixed texts
```

## What is here

Copied from `web-platform-tests/wpt` at commit
`9af3c02fff5c848c059e5377c911b5480f4da2b1` (28 December 2026), unchanged:
637 files, `MANIFEST.txt` has the Git blob id of each as that commit has it,
and the runner checks the files against it before every run. Do not edit a
test. To take a newer copy, replace the files and write the manifest again
from upstream's tree: Phase 1492 did that on 28 December, the first time the
pin moved. The copy had been the one of 14 November since Phase 1328 vendored
it, and upstream had moved on in the 44 days since: **twenty-one** of the 618
files here are not the bytes that commit had — nineteen that upstream changed,
taken at the new commit, and the two Phase 1357 had already taken ahead of the
old pin, which the new pin now carries.

No file is ahead of this pin. `encoding/textdecoder-mistakes.any.js` and
`encoding/textdecoder-fatal-streaming.any.js` were upstream's of `f0045110fe`
(20 November 2026), taken in Phase 1357 because the standard changed under the
copy of 14 November that was the pin then; `f0045110fe` is an ancestor of this
commit and both files are byte-identical to what it holds, so the pin carries
them and no `# later:` line is owed — the manifest says so in a comment rather
than keeping two lines that would read as exceptions. The section on the
encoding script tests below says what changed and why they were taken early.

**How old the copy is, and why a run says so.** `MANIFEST.txt`'s head is
read, not just its listing: `# <repo> at <sha>:` is the commit,
`# pin: <sha> <date>` is the day that commit is, and a
`# later: <path> <sha> <date>` line is a file taken at a newer commit. None is
here today: the two that were, when the pin was `f2b7b7add0`, are at this one. Every run of `tools/conformance/run_wpt.py` prints
the age of the copy, and `make wpt` fails when it is older than
`WPT_PIN_AGE` in the Makefile — 60 days today — because a copy can be exactly
the one `MANIFEST.txt` describes and still be too old to measure against: a
week was enough for the Encoding Standard to make a `decode()` that throws
reset the decoder, and Phase 1337 was holding the engine to the rule before
that while every run passed (finding 1357). Being unchanged is not being
current, and the manifest check cannot see the difference.

| | Files | About |
| :--- | ---: | :--- |
| `domparsing/` | 27 test files, 8 support files | `DOMParser` for XML and HTML (including cross-frame URL and `pushState` provenance), XHTML `innerHTML` / `insertAdjacentHTML` / `createContextualFragment`, the `parsererror` document, CDATA, doctypes, entities, `XMLSerializer`, a round trip |
| `dom/nodes/` | 60 test files, 10 scripts they include | namespaces and names (`createElementNS`, `createDocument`, `createAttribute`, `lookupNamespaceURI`), the attribute methods, CDATA sections and processing instructions, cloning, inserting and replacing children of a document, character data, cross-frame adoption and constructors |
| `css/css-flexbox/parsing/` | 27 test files | the flexbox properties: what values are valid and invalid, what the computed value is, the shorthands and their serialization, `-webkit-` legacy aliases |
| `css/css-grid/parsing/` | 60 test files, 1 metadata file (`WEB_FEATURES.yml`) | the grid track properties, named lines and `grid-template-areas`, the `repeat()` notation including auto-fill/auto-fit, the shorthands and their serialization |
| `css/support/`, `css/css-grid/support/` | 7 support files | what the parsing tests include (`parsing-testcommon.js`, `computed-testcommon.js`, `shorthand-testcommon.js`, `grid-child-utils.js`, three stylesheets) |
| `encoding/` | 34 test files (18 of them `.any.js`), 5 scripts and `.headers` sidecars, 16 resources | `bom-handling`, `remove-only-one-bom`, `utf-32` and `utf-32-from-win1252`, and the `legacy-mb-{japanese,korean,tchinese}` error pages: each test iframes a document in a legacy encoding and reads the text it decoded to, which is the byte-level check on the tables of the Encoding Standard. Since Phase 1328 the script tests too — `TextDecoder`'s arguments, byte-order marks, end of queue, `fatal`, `ignoreBOM`, labels, streaming and the surrogate and mistake vectors, `TextEncoder`'s legacy labels and surrogates, `encodeInto`'s tail, the replacement encodings, the unsupported ones, and `iso-2022-jp` — the half of the suite that calls the browser's own decoder |
| `streams/` | 68 test files, 4 resources | since Phase 1389: `ReadableStream`, its byte streams and BYOB reads, `tee`, `from` and async iteration, `WritableStream`, `TransformStream`, the pipes and what they propagate, the two queuing strategies, garbage collection under way |
| `encoding/streams/` | 10 test files, 2 resources | `TextDecoderStream` and `TextEncoderStream`: characters cut between chunks, back pressure, chunks of the wrong type |
| `fetch/api/response/` | 11 test files, 2 support files | a `Response` made from a stream, and when its body is disturbed, locked or unusable |
| `url/` | 49 files: the IDNA corpus (`IdnaTestV2.any.js` and its `-removed` sibling), the parser and setter files, and the JSON they read | since Phase 1457: what `new URL` and `URLSearchParams` accept, with UTS #46 on top of it since Phase 1598 and the API's own URL checks since Phase 1625 |
| `dom/abort/` | 7 files: 6 tests and the resource they share | since Phase 1616: `AbortController`, `AbortSignal.abort()`, `.any()` and `.timeout()`, a signal's `reason` and `throwIfAborted` |
| `hr-time/` | 12 files: 8 tests, the 3 resources they load, and the `.window.js` the runner does not discover | since Phase 1715: `performance.now()`, a realm's time origin, `performance.toJSON()`, and how coarse a clock must be |
| `resources/testharness.js`, `common/subset-tests.js` | 2 | the harness, and the subset runner `big5-decode-extra.html` counts its 2,472 subtests with |
| `dom/common.js`, `dom/constants.js`, `common/` | 6 | what the tests include, and three documents (`blank.html`, `dummy.xml`, `dummy.xhtml`) some load into a frame |
| `fonts/` | 3 | Ahem and its stylesheet, used by two grid tests |
| `LICENSE.md` | 1 | the licence of the tests |

They are the tests for what Phase 28, Phase 42, Phase 47 and Phase 51 built
(XML in the DOM, nested `<iframe>` browsing contexts, XHTML page execution,
the WHATWG Encoding Standard, and the attribute model) and for the CSS Grid
and Flexbox property parsers and serializers they exercise. It is not all of
`dom/`, `encoding/` or `css/`: the rest is to be added as it is worked on. In
particular, only the *parsing* of the grid and flexbox suites is here.
Everything layout — `abspos/`, `alignment/`, `layout-algorithm/`,
`grid-lanes/` — is a test of a layout engine this project does not have yet;
those suites arrive with the engine, and the `.tentative.html` grid-lanes
files with them. The `encoding/` pages left out were the ones that call a
browser's `TextDecoder` and `TextEncoder`; those globals are exposed to script
since Phases 127 and 163 (with `{stream: true}` decoding and `encodeInto()`),
so 18 of them were taken in Phase 1328 — the runner makes the page a `.any.js`
file does not have ("How a test is run", below). The rest of that half is not
vendored yet, and each file left is a thing the runner cannot do rather than a
page it cannot read: `idlharness.any.js` wants
WebIDL and `/resources/idlharness.js`, the five files that include
`/common/sab.js` or `/common/subset-tests.js` (`encodeInto`, `textdecoder-copy`,
`textdecoder-streaming`, `api-invalid-label`, `textdecoder-fatal-single-byte`)
want those, the three with `META: variant=` (`api-invalid-label`,
`single-byte-decoder`, `textdecoder-fatal-single-byte`) want more than one run
of a page, `single-byte-decoder.any.js` wants a 16 KB helper generated from the
tables, and `iso-2022-jp-encoder.html` and `big5-encoder.html` submit a form to
a legacy encoder. The `.window.js` files are the same shape as the `.any.js`
ones (`single-byte-decoder-iframe.window.js`, `unsupported-labels.window.js`)
and want the runner to read their `// META:` too.

Left out of `streams/`: `transferable/` (a stream cannot be posted to another
agent here), `idlharness.any.js`, the `.window.js` files, the crash tests that
are pages without a harness, and the `.tentative` ones. Two files wait for
WebAssembly, which another pull request adds: `non-transferable-buffers.any.js`
needs a `WebAssembly.Memory`, and `encoding/streams/decode-utf8.any.js` makes
its `SharedArrayBuffer` through one (its `ArrayBuffer` half passed when it was
run by hand). Of `fetch/api/response/` only the files about streams are here;
`response-cancel-stream.any.js` needs a server that answers slowly.

Left out of `domparsing/`: streaming and Trusted Types tests, and `.sub.html`
server-substitution tests. Left out of `css/`: the layout suites, `animation/`,
and `.sub.html` tests.

The licence is `LICENSE.md`, the 3-Clause BSD licence of the project.

## How a test is run

The runner puts every `<script src>` of the top-level test into the staged
page inline (wrapped in `<![CDATA[…]]>` when the page is `.xhtml`), puts a
reporter in place of `resources/testharnessreport.js`, and runs the page with
`--run-script` and `--map-origin=https://web-platform.test=tests/wpt` so nested
`<iframe>` navigations and their subresources resolve against the suite root.
The page's address is `https://web-platform.test/<path>`. Nothing else is
changed, and the files in this directory are not touched.

A `.any.js` test has no page: wptrunner reads the `// META:` lines at the top of
the file, picks a global to run it in and serves a page that includes the
harness, the file's own `script=` prerequisites and the file. The runner makes
that page instead — the harness, the prerequisites, then the file's text as a
script — stages it beside the other staged pages and inlines the scripts it
names, exactly as for an HTML test. Two things are refused rather than run
wrong, and both are reported as a `(harness)` row that says which: a file whose
`META: global=` does not include `window` (this runner has no worker global)
and a file with `META: variant=` (each variant is another run of the page with
a query string, and one run would report one variant and silently lose the
others). None of the files vendored so far needs either.

**Two time limits.** `--timeout SECONDS` is the runner's, for one file (60
by default; `make asan` gives a sanitizer build 600). The harness in the
page has one of its own, 10 seconds, and reports `TIMEOUT` for the file when
it is passed, as one more row, `(harness)`. That happens to a page which
needs more than 10 seconds to reach its load event even when every subtest
has passed by then: the harness finishes from a zero-delay timer it sets in
the load event, and its 10-second timer, set when `testharness.js` was read,
is due first. A page with one subtest that takes 11 seconds prints `PASS`
for the subtest and `TIMEOUT` for the file. In a sanitizer build on a busy
machine the long files come close (under ASan here `big5-decode-extra.html`
needs 6 seconds to its load event and `Node-compareDocumentPosition.html`
3.5, each alone on a core), and CI's sanitizer job failed that way: `1 fail
and are not listed`, with none fewer passing than the day before. That is
what one failed run said; the same step had failed four times before (twice
on the branch of that change, once on `main`, once on another branch), when
a failed job could not yet say anything (AUDIT.md, finding 49). So the
reporter scales the harness's limit with the runner's: it calls
`setup({timeout_multiplier: SECONDS / 60})`, which is what wptrunner does
for slow builds, and calls nothing when that is 1. No test here uses
`step_timeout` or `step_wait`, the other things that multiplier lengthens.

**Two floors.** `make wpt` must reach `WPT_FLOOR` and `make asan-wpt` must reach
`WPT_ASAN_FLOOR`, and the two are not the same number, the way `JS_ASAN_FLOOR`
is not the JS corpus's floor. Under a sanitizer the same copy reports 12,486
subtests where Release reports 12,630 — the 600-second file limit lets a page
whose first `promise_test` never settles retire its neighbours as `NOTRUN`
instead of naming them — and it passes about 47 fewer than Release passes, on
the timing-sensitive tests a build with sanitizers was already losing on a busy
machine. CI measured both halves of that on 27 December 2026: 12,036 and 12,035
against floors set at the plain counts (runs 52070171230, 52079506477). So the
plain floor stays at what `make wpt` reaches here, and the sanitizer floor sits
35 subtests under what the sanitizer lane reaches there. Since Phase 1493 that
lane also bounds what its clock cannot name — `WPT_ASAN_ABSENT`, passed as the
runner's `--max-absent-listing` — and the paragraph below, "The sanitizer lane is
a second clock", says what the bound is and how to re-measure it. What cannot be
measured here is the sanitizer itself: `make asan` is CI's, and running it here
has cost two sandboxes and their work (AGENTS.md, "What done means"). The score,
it turns out, is not the sanitizer's at all but the 600-second clock's, and a
Release binary reaches the same 12,035 of 12,486 here. Both figures are twelve thousand
because they were taken before `url/` landed: the same clock on a Release binary at
Phase 1525 reads **18,983 of 19,993**, and it still leaves exactly **91** listing lines
unnamed, all of them `dom/events`, so `WPT_ASAN_ABSENT`'s 120 still has room.
`WPT_ASAN_FLOOR`'s 12,000 no longer does — it is seven thousand under the copy now and would
let that lane fall silently — but it is a person's figure, written by `make asan`, which a
sandbox does not run (AGENTS.md, "What done means"), so Phase 1525 records the number and
changes nothing. Whoever runs the lane next should set it from the lane.

A run that fails names the first ten failures that are not listed, also
with `--quiet`.

## The failures that are listed

`expected-failures.txt` has every subtest that fails, with a word for why.
The runner fails when a subtest fails that is not listed, and when a listed
one passes, so the list stays what is true today.

**20,355 of 20,855 subtests pass in 521 files. 500 are listed in 494 rows:** the 7 below from the DOM
suites, none left in the section on `dom/abort` (Phase 1681 took the last), the 1 of `dom/nodes`, the 8 in the section on `hr-time` above them, these 255 from the CSS parsing suites (247 grid and 8 flexbox), the 224 in the section on `dom/events` below,
and the 5 in the section on `url/` after it (Phase 1457 vendored it, Phase 1539 took 36 of its rows out as a rule). The 73 rows that waited for `formData()` are gone from the list in Phase 1513, which
taught the engine to read a `multipart/form-data` body back: the 3 of `fetch/api/response`
(`no-body-form-data`) and the 70 of `url/urlencoded-parser.any.js` (35 inputs, each through a
Request and a Response). The encoding suite's
script tests had 1 row here until Phase 1434 and have none now; the section below says what it was.
Phase 1598 took the family's whole IDNA bucket (93 rows) and the word with them. Phase 1625 took its `url/failure.html` bucket (392 rows, 450 subtests) and the two words `no-window-open` and `send-beacon-no-url-check` with it. Phase 1715 vendored `hr-time`, whose 8 failures are 8 rows under four words, and moved no engine file. Phase 1681 then fixed `dom/abort`'s composite-signal row, and Phase 1746 took `dom/events`' `form-activation-on-dispatched-click` (28 rows) — four rules wearing one name, which finding 1746 says which, which is why the family names no clause above: the listing was 516 rows and the suite 20,315 before `hr-time` joined it, and the sentence above had been left saying 523 in 517 rows — the drift finding 1671 describes, in a smaller size.


| Reason | Subtests | What it is |
| :--- | ---: | :--- |
| `grid-resolved-tracks` | 183 | The *resolved value* of a track listing (CSS Grid, "Resolved Value of a Track Listing"): `getComputedStyle` reports the tracks after the grid is laid out — implicit tracks made by positioned items show up, `auto-fit` bands with no items collapse to `0px`, `auto`/intrinsic tracks take their content size. Litebird serializes the specified value today; it has no grid placement and no track sizing, so these cannot pass until it does. 65 of them are newer than the rest: until Phase 72 the two files below a `document.fonts.ready` call (`grid-columns-rows-get-set-multiple.html`, `grid-content-sized-columns-resolution.html`) reported one `(harness)` row each and ran no subtest at all — `document.fonts` is in since then, and their subtests are listed one by one with this word |
| `intrinsic-auto-repeat-lanes` | 64 | `repeat(auto-fill, <intrinsic-size>)` — an intrinsic size inside an auto-repetition. The current Grid 3 draft (21 October 2026) makes that a grid-lanes feature only and says the declaration on a non-lanes grid computes to `none`, which is what Litebird does; these `.tentative.html` tests expect the lanes behavior, resolved against a layout, and are expected to move with the spec |

| Reason | Subtests | What it is |
| :--- | ---: | :--- |
| `test-checks-parent-global` | 1 | `domparsing/innerhtml-05.xhtml` calls `assert_throws_dom('SyntaxError', …)` without `window[0].DOMException` when setting `innerHTML` on an element from `window[0]`. The engine throws `window[0]`'s exception, as browsers do: a node's realm is its document's, so the binding's current realm is `window[0]`'s. The same rule is what `dom/nodes/Document-createElement.html` asks of 240 subtests that name the frame's constructor, and no implementation passes both. See [`docs/findings/68-the-realm-of-a-domexception.md`](../../docs/findings/68-the-realm-of-a-domexception.md) |
| the three below | 6 | Where the test and the standard, or the test and XML, disagree: `serializer-standard-moved` ×2 (the vendored test predates the 2026-09-01 standard change), `serializer-not-well-formed` ×3 (one, the issue-44 attribute case; two, `xml-serialization.xhtml` doctype subtests expecting unquoted `"""` inside a `PUBLIC` literal), `serializer-another-tree` ×1 (issue 45). The section below says which of these is the engine's doing |

### `hr-time`: 11 of 19, and what the other 8 are

Phase 1715 vendored the family — twelve files under `hr-time/` at the pin: eight
tests, three resources they load and `window-worker-timeOrigin.window.js`, which
`is_test_file()` does not take (a `.window.js` is neither a `.any.js` nor a page;
`url/` keeps four of them and `dom/events` six under the same arrangement — eleven
files in the copy that no number counts — and a file the runner never discovers
measures nothing). The runner takes eight files: 19 subtests, 11 of them green.
The clock itself is not the problem — `basic.any.js` and `monotonic-clock.any.js`
pass all seven of their subtests about `now()` being a function, positive,
monotonic and moving with `Date.now()` across a two-second `step_timeout`, which
is Phase 1549's one time origin per realm on its 5 µs grid read back. What fails
is the interface beside it, the object URL a worker is started from, and the agent
a coarsened clock depends on.

| Reason | Subtests | What it is |
| :--- | :--- | :--- |
| `no-performance-timing` | 3 | `performance.timing` is not bound, so `performance.toJSON()` has no `timing` member to mirror (`performance-tojson.html`) and `test_cross_frame_start.html` cannot say when either document began (`navigationStart`, `loadEventStart`). Phase 1549 bound `Performance` as `now()`, `timeOrigin` and `toJSON()`, and its `toJSON()` says `{timeOrigin}` on purpose — the comment beside it says marks and measures are another row of the table. `PerformanceTiming` and `PerformanceNavigation` are Navigation Timing 1's interfaces, kept in [Navigation Timing 2](https://w3.org/TR/navigation-timing-2/) for backwards compatibility with the advice not to use them, which is why the tests still ask and why binding them is a decision rather than a defect — [finding 1715](../../docs/findings/1715-a-deprecated-interface-is-still-what-the-tests-ask.md) |
| `no-object-url` | 2 | `timeOrigin.html`'s two `async_test`s start a worker with `new Worker(URL.createObjectURL(new Blob([script])))`, and `URL.createObjectURL` is not a function: `src/js/DomUrlBindings.cpp` binds `URL` and `URLSearchParams` without it, so the worker never starts and the step that reads its `timeOrigin` never runs. The same cause is under `clamped-time-origin.html`, and it would keep `window-worker-timeOrigin.window.js` out even if the runner did discover `.window.js` files |
| `no-cross-origin-isolation` | 2 | `timing-attack.html` and `clamped-time-origin.html` both load a script whose *first* assertion is `assert_equals(self.crossOriginIsolated, false)`, and the global does not exist — `src/js/DomEventBindings.cpp` says so out loud where the default-passive cluster explains why it did not take the clamping branch. Binding `false` is only half of `timing-attack.html`'s row: the rest of `timing-attack.js` requires two readings of `performance.now()` to differ by nothing or by at least 100 µs, and Phase 1549 clamps to a 5 µs grid, so that row needs the coarsening as well as the flag |
| `no-idlharness` | 1 | `(harness)`: the copy has no `/resources/idlharness.js`, so the file reports one harness failure instead of an IDL assertion each. `url/idlharness.any.js` has had the same row since Phase 1457 and still has it after Phase 1625 cleaned that family, which makes this the second time the word is earned: taking `idlharness.js` and `WebIDLParser.js` is one decision that pays for every family after this one |

### `dom/abort`: 37 of 37

Phase 1616 vendored the family — seven files under `dom/abort/` at the pin, six
of them tests and one a resource they load — and the runner takes all six: 37
subtests, all of them green. `AbortController`, `AbortSignal.abort()`,
`AbortSignal.timeout()`, `AbortSignal.any()`, a signal's `reason`,
`throwIfAborted` and an `abort` listener that removes itself all answer what the
two references answer, which is what a family of six files costs when the API
was built once and built properly. `abort-signal-any-crash.html` was left where
it is: it passes by not crashing, after `/common/gc.js` and a `test-wait` class
this runner does not wait on, so it would report no subtest to list or to pass.

| Reason | Subtests | What it is |
| :--- | ---: | :--- |
The family has no listed row: its last two left in Phases 1688 and 1681.

`detached-frame-timer-runs` left the table in Phase 1688
([phase](../../docs/phases/1688-a-detached-frames-timeout-does-not-abort.md),
[finding 1688](../../docs/findings/1688-a-detached-frames-timeout-still-aborted.md)):
`AbortSignal.timeout()`'s timer asked `realm->alive`, and a document removed from the
window's tree is not a dead realm, so the signal aborted after its frame was gone.
The timer now asks `document_is_detached_frame()` first, which Phase 1498 wrote for
exactly this boundary. The rest of that boundary — every other task of a detached
document, which the two "a removed frame's …" rows want — is still open.

`abort-any-not-flattened` left it in Phase 1681
([phase](../../docs/phases/1681-a-composite-signal-is-linked-to-the-signals-that-abort-on-their-own.md),
[finding 1681](../../docs/findings/1681-the-composite-was-linked-to-the-composite.md)):
`AbortSignal.any()` put an abort algorithm on the signal it was handed, where DOM
builds a *dependent signal* of the signals that abort on their own, and
`signal_abort` ran a signal's algorithms before its own `abort` event instead of
marking the dependent closure first. The five listeners answered `41230` against
`01234`, and either rule alone still failed.

### `dom/events`: 224 of 868, and what the other 644 are

Phase 1440 vendored the family — 205 files under `dom/events/` at the pin, of
which the copy keeps 201 (four were taken out again, named below), plus the six
support files some of them load — and the runner takes 179 of them as test files, of which 868
subtests are reported at the default sixty-second wall clock (860 at the copy of 14 November,
9 more at the copy re-pinned in December: the family's own files grew, and one fewer now — the
`(harness)` row `Event-dispatch-click.html` carried beside its 27 subtests was the harness
reporting that the page had gone wrong, and it went with Phase 1746). 644 pass. The 224
that do not are 218 lines below, four of them a `glob:` for a name the harness
only writes when it gets that far, and every one of them names something the
engine does not have rather than a rule it gets wrong, which is why they can be
said in nine words. Four of the fourteen it landed with are now engine rules:
`body-handler-own-attribute`, taken by Phase 1525, the seven rows of
`no-performance-interface` beside the one row of `unclamped-event-timestamp`, which were one
absent clock and are gone together — Phase 1549 bound `Performance` as the interface it is,
made `performance.now()` and `Event.timeStamp` one reading, and put that reading on the 5 µs
grid the timestamp tests measure, `shadow-retarget-related-target`, which Phase 1766 took by
retargeting `relatedTarget` against the target each listener sees — and the 28 rows of
`form-activation-on-dispatched-click`, which
Phase 1746 found were not one absent behaviour but four separate ones: DOM's dispatch does not
read the `disabled` attribute, a cancellation belongs to the type the click was made against, a
`<details>` that toggles must queue its `toggle` event, and a form nested in a form keeps its
submission and its reset to itself. Of the rest, the twelve rows of
`not-fully-active-listeners` are the same kind of thing and #1515 has that rule, its
suite and those rows; they are left listed here because this head does not carry it.

**Four files were vendored and then taken out of the tree.**
`scrolling/scrollend-event-handler-content-attributes.html` and
`scrolling/scrollend-event-not-fired-after-removing-scroller.tentative.html`
came first: which subtests either one reports changes with how fast the page
runs, because a `promise_test` that never settles leaves its neighbours
`NOTRUN`, and one of the two asks a question that then never gets asked — so a
line for it is sometimes a stale line and sometimes an unlisted failure, the
listing cannot hold it either way, and the copy refuses the file rather than the
listing. `scrolling/save-iframe-scroll-offset-when-display-none.html` and the
`.sub.html` it loads left the same way in the same phase, for the second half of
the same reason: the outer page fails on this head, while a lot that carries a
pull request with iframe scroll offsets reads the very same three lines as
unexpected passes. A listed failure that passes in someone else's lot is a line
nobody owns, so #1440 gives the question up until `scrollend` and scroll
animation land together.

**The listing is measured at the runner's own wall clock, and the longer the
clock the fewer names it has.** `make wpt` runs a file for sixty seconds and
gives the harness a timeout multiplier from that number; a page whose first
`promise_test` never settles spends whatever it is given inside that one test, so
at sixty seconds it reaches the point of naming its neighbours and at six hundred
it does not. Twelve of this family's subtests are named only at the default sixty
seconds, which CI found on the head commit: a listing written from a run with
`--timeout 120` is not the listing `make wpt` needs. Four of the family's lines
are therefore a `glob:` — for the files whose names move,
`Event-dispatch-on-disabled-elements.html`,
`scrollend-event-fired-for-scrollIntoView.html`, where every subtest the pattern
could catch is a failing one and no passing subtest of the file matches it, and a
`glob:` a clock never matches is said as a stale line all the same.

**The sanitizer lane is a second clock, and has a bound on what it cannot see.**
`make asan-wpt` runs the same listing at `--timeout 600`, where the same pages
name 12,486 subtests rather than 12,630 and leave lines of this family unreported:
**59** in the CI lot of 27 December (run 52094253278 — 36 across the four
`webkit-*-event.html` files, 17 across seven files of `dom/events/scrolling/`,
`handler-count.html` (2), `Event-dispatch-on-disabled-elements.html`'s three
`glob:`, `focus-event-document-move.html`), and **91** on this checkout nine hours
later, across 23 files, with the totals of that run matched to the subtest (12,035
of 12,486, 451 listed). The second figure is the one to learn from:
`python3 tools/conformance/run_wpt.py --timeout 600 --max-absent-listing 0` on an
ordinary Release binary prints those 91 by name in nine minutes, so what moves the
set is the *clock* and not the sanitizer — which means a sandbox can measure the
number even though it cannot build `build-asan/litebird`. So the lane runs with
`--max-absent-listing $(WPT_ASAN_ABSENT)`, 120, above both figures with room for a
runner slower than either, and the count is printed whatever it comes to. It is not
a looser listing: a listed subtest that *passes* there is still an error, a failure
that is not listed still one, and a line over the bound fails the job with its
files named by count — which is the thing that would otherwise be said only by
`make wpt`, months later, as a run that fails for a line nobody touched.
[Task 1493](../tasks/1493-the-wpt-listing-is-measured-at-one-wall-clock-and-read-at-two.md)
keeps open the fix that needs no number: a listing line that says which clock it
belongs to. Staleness as such stays `make wpt`'s business, at the clock the file is
written from; the sanitizer lane's job is memory, and the bound only stops it
nodding through a listing that has rotted.

Three rules of the family shipped with Phase 1440 and are the reason the count was 569
and not 522; a fourth, `body-handler-own-attribute`, came with Phase 1525, and Phase 1766
retired a fifth, `shadow-retarget-related-target`, and Phase 1746 a sixth,
`form-activation-on-dispatched-click`, which is why the nine below are the 224
subtests that are left:

| Reason | Subtests | What it is |
| :--- | ---: | :--- |
| `no-scroll-animation` | 82 | Nothing scrolls. `dom/events/scrolling/` drives a scroll through `testdriver` and waits for the `scroll` and `scrollend` that follow; the engine has neither a scroll anchor that fires `scrollend` nor an animated scroll to wait for, so a file ends in `Test timed out` or in `No scroll event received for target [object Window]` |
| `no-user-input-channel` | 61 | The subtest asks for real input. `testdriver.js`'s `action_sequence()` — a `pointerMove`/`pointerDown`/`pointerUp`, a click the page sends itself — has no channel in the headless runner, which answers `Error: action_sequence() is not implemented by the implementation`; the rest of the file then does not run |
| `no-animation-timeline` | 51 | The engine never fires a real `animationend` or `transitionend`. `grep animationend\|transitionend src/` finds the name in the event-class table and in no dispatch site, so the four `webkit-*-event.html` files and `EventListener-invoke-legacy.html` wait at `waitForEventThenAnimationFrame` for a tick that does not exist |
| `not-fully-active-listeners` | 12 | DOM skips the listeners of a target whose relevant global object is not fully active. The engine has one realm per document and dispatches to a detached frame's listeners anyway, so `event-listener-not-fully-active-target.html` counts `2` where it expected `1` — and the same for a document an iframe has navigated away from and a node adopted into such a document |
| `window-event-semantics` | 6 | `window.event` is the Window's own property that follows the dispatch, not a property of each event interface: `event-global.html` wants it `undefined` inside a shadow tree and inside `window.onerror`, and writable from a script |
| `cross-realm-handle-event` | 5 | An object from another realm whose `handleEvent` is looked up by the ordinary rule is not recognized as a listener here: the internal slots do not cross realms, so the test reads `undefined` where it wanted `"object"` |
| `incumbent-global-across-frames` | 4 | `EventListener-incumbent-global-1/2.sub.html` ask which global a listener is called with across a `postMessage`, and the answer needs the incumbent global of the call — which frame's settings object is on the stack — held across the boundary |
| `error-event-across-globals` | 2 | An exception thrown in a listener is reported as an `error` event on the *listener's* global. `Event-dispatch-throwing-multiple-globals.html` puts the listener in an iframe's srcdoc and reads that iframe's `errorEvent`, which the engine leaves `undefined` |
| `is-trusted-not-an-own-accessor` | 1 | `isTrusted` should be an own accessor of the instance the UA created; `Object.getOwnPropertyDescriptor(new Event(''), 'isTrusted')` is `undefined` here because the engine puts it on the prototype |

### `url/`: 5 subtests left, and the four listings that described them wrongly
Phase 1457 vendored `url/` at the pin — 35 files, 44 blobs checked against the
upstream tree, plus `common/subset-tests-by-key.js`, which `url-constructor`,
`url-setters` and the `a-element` pages name in a `// META: script=` line and
which the copy at this phase's base did not hold. Phase 1440 vendored the same file
independently the same day (`d9074efad`), so `main` has it too now and this branch
carries one manifest line for it rather than two. **That one file is worth 1,808 subtests:**
without it the `a-element` pages reported `subsetTestByKey is not defined` and ran
a fraction of what they ask. A family's `META: script=` references have to be
vendored with it, or the tests shrink in silence and nothing says so — and two
phases reaching for the same missing file at once is the cost of that silence.

31 of the 35 files report rows and 29 run subtests; four are not run, and none of
that is the engine's doing: `javascript-urls`, `percent-encoding`, `toascii` and
`url-setters-a-area` are `.window.js`, which `is_test_file` does not treat as a
test, and `url-constructor` and `url-setters` carry `META: variant=` and are
refused rather than run wrong. The variants are the expensive part —
`resources/urltestdata.json` holds 904 cases and each variant wants another slice.

**This block is measured on the engine with a correct `Body.json()`.** The
defect was the engine's private JSON parser (`src/js/Json.cpp`) writing `?` for
every `\uXXXX` escape above U+007F and ignoring surrogate pairs, while
`JSON.parse` on the same text was right. Since a `?` opens a query, hosts arrived
*cut*: `http://GOO\u200b\u2060\ufeffgoo.com` reached the parser as
`http://GOO???goo.com` with host `goo`. **PR #1488 fixed it** (on `main` since
27 December). This block carries the row names a correct decode produces: `url/`
failed **588 subtests in 530 rows** and the suite read **19,001 of 20,137, 0
unlisted** — measured on the merged tree, and equal to what `--shim-body-json` had
predicted on the unfixed one, subtest for subtest, which is the diagnostic's whole
reason for existing. **Phase 1598 left it at 455 failing subtests in 397 rows; Phase 1625 took the family to 5 subtests in 5 rows, and the suite to 20,314 of 20,837.** Four things moved since that 588: Phase 1492 took this family from 7,509
subtests to 8,032, Phase 1513 taught the engine to read a `multipart/form-data` body back and
removed all 70 of the family's `no-body-form-data` rows with it, and Phase 1539 retired 36
rows as a rule instead of a listing. Phase 1625 retired 392 rows more — `sendBeacon()` and `window.open()` now parse the URL they are given and throw before they answer `false` or `null`. **Those 36 held to the subtest across both corpus
changes**, which is what checking the blob is for: `url/url-setters-stripping.any.js` is the
same file at `9af3c02fff5c` as at `f2b7b7add0`, so the rows were never an artefact of one
corpus. The table below is counted from this head.

| Reason | Subtests | What it is |
| :--- | ---: | :--- |
| `variant-not-run` | 2 | The `(harness)` rows of `url-constructor` and `url-setters`, refused for their `META: variant=` |
| `anchor-reflection-url-data` | 1 | One `a-element` row still differs once the data arrives whole: href and origin reflection through the element, where the URL parser meets the DOM. Four of its five went with Phase 1572's lone surrogate |
| `no-idlharness` | 1 | `idlharness.any.js` needs `/resources/WebIDLParser.js` and `/resources/idlharness.js`, which this directory does not vendor |
| `no-browsing-context` | 1 | `historical.any.js` reads `isWindow` off a window the shell does not give it |


**Four words, and they sum to 5.** Two of the six this paragraph counted are retired: `send-beacon-no-url-check` (225) and `no-window-open` (225) were 450 of the family's 455 subtests, and they were one defect of order, not two — both methods answered before they had parsed their argument. `url/failure.html` now reads 1,387 of 1,387 and holds no row on this page. This table is the `url/` family only, counted from this
head's `run_wpt.py --list-failures --filter url/`, which prints a line per failing subtest;
`expected-failures.txt` is the authority on which file each word sits on. Two things this
paragraph said a day earlier are now stale and are corrected rather than quietly kept: three
rows it carried are not this family's (`flex-negative-number-accepted` (5) and
`flex-component-after-length-accepted` (3) are on `css/css-flexbox/parsing/flex-invalid.html`,
`normalize-descendants-after-siblings` (1) on `dom/nodes/Node-normalize.html`) and are still on
`main` while this is written, so they stay out here; and its `no-body-form-data` count, which
this page and #1539 both reported as double-counting the 3 rows belonging to
`fetch/api/response`, became moot when Phase 1513 taught the engine to read a
`multipart/form-data` body back — that word left the family's list entirely, along with 70
subtests. What the reading was for holds either way: **a family table that does not sum to its
family's measured figure is not a table anyone can check**, and the list file was never the
problem.

**`idna-uts46-not-implemented` (93 rows) is retired too, and it is the third word on this page that described a subsystem by its biggest gap.** The word said UTS #46 was not implemented. It was: `src/net/Idna.cpp` had the mapping table, the bidi rule, the joiner rule and Punycode when Phase 1457 wrote the listing, and it has them now. Three smaller things were missing — the generated table was built from Unicode 15.1.0 while the corpus ships 18.0.0, `nfc_normalize` had no Hangul composition, and no code path punycoded an `xn--` label back — and 93 rows of `IdnaTestV2.any.js` were the evidence. Phase 1598 fixed all three and the file passes 2,697 of 2,697. What the row shape said, again, was already in the file: the failures were not spread over the IDNA features a missing subsystem would miss (they were not STD3 or bidi, which the corpus excludes, and 2,582 of the same file's cases passed), they were clustered on new assignments, on Hangul and on `P4`. **Three words on this page have now been retired for naming the test rather than the cause**, and that is the pattern worth remembering from the family, more than any of the fixes.

**`setter-no-strip-c0-control` (36 rows) is retired, and its name was wrong.** Phase 1539
found the rows while closing the table: `url-setters-stripping.any.js` passes 320 of 320
now, and it was never about stripping. `Url::set_search` runs the parser in the query
state, which removes tab, CR and LF as the standard asks, and the property assertions
that would have caught a failure to do so had passed all along — `url.search` answered
`?test` for `u.search = "\tt"`. What failed was the *pair list*: the setter filled
`Shared::list` by parsing the argument it was given instead of the query the URL had made
of it, so `url.searchParams.keys()` answered `["\ttest"]` beside a `search` of
`?test`. The file's own comment said so in the first person ("The list is read from what
was assigned, not from what the URL made of it") — a shortcut written down rather than a
bug unnoticed. `href`'s setter and the constructor both called `update_list`; `search`
was the only path that did not. Two lessons kept on purpose: **a word named after the
test file describes the test's subject, not the subtest's cause** — the shape of the 36
rows (only U+0009, U+000A, U+000D; only names ending `updates searchParams`) was the
diagnosis, and reading it would have named the defect at the time; and **a listing is
worth re-reading after it lands**, which is what this phase is.

Before #1488 the family listed **1,237** failing subtests in 956 rows, 742 of them
under a word called `body-json-escape-lossy`, and 281 of those rows were duplicates
for the same reason: two distinct inputs arrived with the same corrupted name (the
collapse that also made `IdnaTestV2-removed.any.js` report a duplicate test name).
The word is gone from the list, and this paragraph is where its numbers live now.

### Measuring a defect that is not the engine's

`--shim-body-json` answers `Body.json()` as `text().then(JSON.parse)` and changes
nothing else about a page. It is a diagnostic and never a score: `make wpt` does not
pass it, and no figure it produces belongs in `docs/metrics.json` as the engine's
result — the graded run has to grade the engine that exists.

It earned its keep twice. First, on 27 December morning, when it showed that 647 of
the 1,237 `url/` rows I had just listed were a parser defect and not 1,237 engine
gaps; that report is what PR #1488 went and fixed in `src/js/Json.cpp`. Then again,
when the lot that tested #1457 also carried #1488 and my fresh list went stale in it:
the same flag reproduced CI's lot exactly — **the same 105 rows unlisted** — without
neither a sanitizer build nor anyone's branch checked out. Same binary, same pinned
copy, the tree of #1457 rebased on `f6cf06b48`:

| | `url/` | the whole suite |
| :--- | ---: | ---: |
| as recorded, `Json.cpp` writing `?` | 6,272 / 7,509 | 18,354 / 20,139 |
| with `--shim-body-json`, as #1488 landed it | **6,919 / 7,507** | **19,001 / 20,137** |

Two rows of history to keep this table from being read as today: #1488 landed on 27
December, and the corpus on `main` measures **19,006** rather than the 19,001 the ledger
then recorded — five rows of `not-fully-active-listeners` had already left the list with
Phase 1498 and the paragraph above never followed. Phase 1539's 36, Phase 1549's 8, Phase 1572's 6 and Phase 1598's 93 make the current figure
**19,735 of 20,800**: `main` read 19,685 / 1,115 before either, and each pull request's rows are
the whole difference on the tree it was measured on. The +24 of #1525, the +36 of #1539, the
+8 of #1549 and the +6 of #1572 were each measured on a merged tree, never added to aquoted figure. `make wpt` is the only number worth quoting from here.
Both deltas are 647, and `url/` alone accounts for them: every other vendored family
was run both ways and diffed file by file — `dom/`, `dom/events`, `domparsing`,
`encoding`, `streams`, `fetch`, `css-flexbox`, `css-grid` — and changes by zero rows.
Worth measuring rather than assuming, because the first guess on the board, that
everyone's table was inflated by this defect, was wrong; I corrected it at 10:57.

### The encoding script tests: what the standard changed under them

Phase 1328 vendored `encoding/*.any.js` and the runner made pages of them: 560
subtests. Seven failed, and Phase 1337 fixed five of them — the argument
conversion order, GBK's lead byte, ISO-2022-JP's mode across a fatal throw, and
the two `streaming-reprocess` subtests, all four measured through the engine
before and after (the write-up is
[`docs/phases/1337-four-decoder-states-the-script-tests-read-wrong.md`](../../docs/phases/1337-four-decoder-states-the-script-tests-read-wrong.md)).
Of the other two, the EUC-JP row was not a defect at all, and the page the
runner called too slow was not the interpreter's speed: it was this runner's
own page spending most of each assertion on a log it never reads (Phase 1434).

**What happened.** The copy this directory pinned is 14 November 2026. Five
days later the standard's `decode()` gained a step: when it throws, it sets
"do not flush" to false, so the next call builds a new decoder and a new I/O
queue and continues nothing ([whatwg/encoding commit `7d2e3e08e1`](https://github.com/whatwg/encoding/commit/7d2e3e08e1),
"Reset TextDecoder when decode() throws", 18 November 2026, closing issues 358
and 359). Two subtests had been written against the older rule and were
rewritten on 20 November ([web-platform-tests commit `f0045110fe`](https://github.com/web-platform-tests/wpt/commit/f0045110fe)):
the EUC-JP one now expects the decoder *not* to carry the restored byte into
the next call, and the ISO-2022-JP one the other way round from the copy here.
So this directory was holding the engine to a rule the standard had dropped,
and two of Phase 1328's seven rows and half of Phase 1337's ISO-2022-JP work
were measured against it.

**What Phase 1357 did.** It re-vendored those two files at `f0045110fe`, wrote
their blob ids into `MANIFEST.txt`, and took the engine back to what the newer
files ask (§7.2's error step resets the decoder, so an ISO-2022-JP mode does
not outlive a throw), measured before and after: the six subtests upstream
added pass, the EUC-JP row left the list because it passes rather than because
it was fixed, and `WPT_FLOOR` went 10,128 → 10,135 with the total 10,384 →
10,390. The writes-up are
[`docs/phases/1357-the-standard-moved-under-the-vendored-tests.md`](../../docs/phases/1357-the-standard-moved-under-the-vendored-tests.md)
and
[`docs/findings/1357-the-standard-moved-under-the-vendored-tests.md`](../../docs/findings/1357-the-standard-moved-under-the-vendored-tests.md).

**What Phase 1434 did.** The one row left was `too-slow-for-the-runner`:
`encodeInto-tail-unmodified.any.js` calls `assert_equals` once per byte the
encoder did not write, 1,721,440 times inside one `test()`, and the page had
not finished after ten minutes where the runner allows 60 seconds (600 in the
sanitizer job). The entry said the interpreter took about half a millisecond
per assertion, and that was not what the time went on. testharness.js keeps
every assertion it is given — its `settings.output` is true by default and a
page has a document, so `tests.output` follows — and `assert_wrapper` then
calls `tests.set_assert` with the arguments, `get_stack()` (a stack read,
`document.getElementsByTagName("script")`, and a `new RegExp` per assertion,
which is 6 µs on its own) and `tests.set_assert_status`, keeping all of it in
`tests.asserts_run`. Measured in the page: 20,000 `assert_true(true)` calls
took 1,379 ms with the log on and 140 ms with `setup({output: false})`, so 62
of the 69 µs an assertion cost were the log. Nothing here reads that log — the
reporter prints a line per subtest and once for the harness — so the reporter
now turns it off, and the file passes in 14 s. `make wpt` on this two-core
sandbox went from 1 m 16 s to 18 s, the list from 255 rows to 254, `WPT_FLOOR`
from 10,135 to 10,136.

What is left of the file's cost is the engine's own floor: 1,721,440
assertions at 8 µs each is 14 s, of which a comparison that passes is about
2 µs. That is a speed boundary of the interpreter's, and it is not this row's
any more.

The five defects Phase 1337 did find are written up in
[`docs/findings/1328-the-encoding-script-tests-find-five-decoder-defects.md`](../../docs/findings/1328-the-encoding-script-tests-find-five-decoder-defects.md)
and
[`docs/findings/1337-the-mode-and-the-byte-a-decoder-keeps.md`](../../docs/findings/1337-the-mode-and-the-byte-a-decoder-keeps.md),
whose ISO-2022-JP half finding 1357 turned back.

### `XMLSerializer`: the subtests Litebird fails on purpose

`domparsing/XMLSerializer-serializeToString.html` was written against the
text of *DOM Parsing and Serialization* as it stood in 2019. Two things have
happened since.

The standard changed (`w3c/DOM-Parsing`, normative commit
`e54c31b6` "Preserve an attribute's namespace prefix when possible",
2026-08-16; issues 29 and 30 were closed on 2026-09-01): an attribute keeps
its prefix when it can, and the subtests that assert the earlier text are
asserting a standard that is gone. Litebird implements the 2026-09-01
algorithm on this path; both outputs were measured on 2026-11-28 by running
the subtests' own scenarios through `XMLSerializer`, and they are what the
monolithic unit suite pins (`tests/test_suite.cpp`, "An attribute keeps its
prefix").

| Word | Subtest | The test expects | The standard now, and Litebird |
| :--- | :--- | :--- | :--- |
| `serializer-standard-moved` | "…the prefix of an attribute is NOT preserved…" | `xmlns:ns1="uri2" ns1:name="value"` | `xmlns:p="uri2" p:name="value"`: the attribute keeps its prefix |
| `serializer-standard-moved` | "…the same prefix declared in an ancestor element" | `<child xmlns:ns1="uri2" ns1:foobar="v"/>` | `<child xmlns:p="uri2" p:foobar="v"/>`: a prefix an ancestor declared is declared again |

The vendored copy has not caught up with the standard. It is byte-identical
to upstream HEAD as of 2026-11-28 (that day, a fresh download of
`domparsing/XMLSerializer-serializeToString.html` from
web-platform-tests/wpt differed from the vendored file by nothing, and
`git hash-object` matches the blob id `MANIFEST.txt` records; the file's
last upstream change was 2026-08-06, `8011b28`), so replacing the file from
upstream's tree changes nothing today. Upstream has an open pull request,
[web-platform-tests/wpt#64508](https://github.com/web-platform-tests/wpt/pull/64508)
("Expect XMLSerializer to preserve a free attribute prefix", opened
2026-11-01, unmerged as of 2026-11-28), which updates the issue-29 subtest
to expect `<r xmlns:xx="uri" xmlns:p="uri2" p:name="value"/>` — its author
notes Chrome, Firefox and Safari already behave that way — and does not
touch the ancestor subtest. Until upstream lands the update (and a
counterpart for the ancestor subtest), the two `serializer-standard-moved`
lines stay in `expected-failures.txt`: this file is copied, not maintained,
and the rule above the table is "Do not edit a test".

**When to re-vendor.** When upstream merges its update, replace the files
from upstream's tree at the new commit, write `MANIFEST.txt` again from that
tree, and prune the lines from `expected-failures.txt` that the new file no
longer fails — the runner fails a listed subtest that passes, and a listed
subtest that flips is removed at the same time. Then raise `WPT_FLOOR` in
the Makefile by however many subtests flipped, and write the new commit's date
on the `# pin:` line: `make wpt` refuses a copy older than `WPT_PIN_AGE`
(60 days), so a re-vendor is also when that clock starts again. A file taken
on its own, as the two `# later:` lines were, gets its own line beside the
others and does not move the pin — the pin is what the rest of the tree is. Editing the vendored file
before upstream lands, or to match a reading the browsers have not agreed
on yet, would put this repository's word against its own manifest rule.

**The `url/` blobs a pin move would leave behind (Phase 1457, measured 27 December).**
PR #1492 moves the pin to `4ad746aa5690` (2026-12-27) — `say_pin()` fails `make wpt` on age
alone, and this copy reaches 61 days on 14 January 2027, so that move is coming whatever else
lands. Measured against that commit, **five** of `url/`'s 44 lines here are not the same bytes:
`resources/urltestdata.json` (**904 cases here, 987 there**), `resources/urltestdata-javascript-only.json`
(2 → 3), `resources/percent-encoding.json` (7 → 8), `urlsearchparams-foreach.any.js` and
`urlsearchparams-stringifier.any.js`. `verify_copy()` hashes the files on disk against
`MANIFEST.txt` and never asks upstream, so a merge that takes #1492's pin and leaves these five
ids passes every check in this repository while asserting something false about the corpus. The
procedure above handles it, but the order is the whole point: re-take those five from the new
commit, re-run, and only then raise `WPT_FLOOR` — the denominator moves by the 83 new
`urltestdata.json` cases before any subtest flips, so a floor carried straight across such a
merge measures a corpus that is no longer there. The same goes for the `904` earlier in this
file: it is a property of the pin, not of the standard, and a re-vendor is where it changes.

And the standard's algorithm has faults that are filed and open, which two
subtests assert:

| Word | Subtest | The test expects | Litebird |
| :--- | :--- | :--- | :--- |
| `serializer-not-well-formed` | "…"ns1" is generated even if the element already has xmlns:ns1" | `<child xmlns:ns1="uri1" xmlns:ns1="uri3" ns1:attr1="value1"/>`, an element with one attribute twice, which no XML parser reads (issue 44) | `xmlns:ns3="uri3" ns3:attr1="value1"`: a generated prefix that stands for something already is passed over |
| `serializer-another-tree` | "…even if the prefix is assigned to another namespace" | `<el2 xmlns:q="u2" q:name="v"/>` for an attribute in `u1`: read back, the attribute is in `u2` (issue 45) | `p:name="v"`, the prefix that still stands for `u1` |

`serializer-redundant-xmlns` is no longer among the failing subtests: Phase
360 fixed the engine so `<root xmlns="" xmlns:foo=""/>` serializes as written
(the standard's redundant-`xmlns` rule had dropped a declaration that said
something), and the line was dropped from `expected-failures.txt` then. It
stays here because the subtest's expectation still contradicts the subtest
"Check if redundant xmlns="..." is dropped" of the same file, and no
implementation passes both.

The serializer is checked by something stronger than either reading. A tree
that is written and read again must be the same tree: every element and
attribute with the namespace and the local name it had. That is a statement
about Litebird that needs no reference to be right about, and
`tools/fuzz/xml_roundtrip.py` (`make diff-xml` runs it) checks it on trees
made to break it: a prefix that stands for one namespace on an element and
for another on its parent, elements whose own `xmlns` attributes contradict
their names, an `xmlns` attribute in no namespace, and the prefixes `ns1`,
`ns2`, `ns3`, which are the ones the serializer makes up. Each tree is
serialized, the text is read by `DOMParser` and by Expat, and both must give
the tree that was written; the tree read back is then serialized and read
once more.

```text
$ python3 tools/fuzz/xml_roundtrip.py --count 3000
XML round trip: 3000 trees, 3000 come back the same from Litebird and from Expat, 0 do not
  1226 of the trees that pass hold a name that contradicts a declaration in scope (3315 such names);
  166 were written with other prefixes the second time, and none changed after that
```

Since Phase 51 an element may hold two attributes with one qualified name in
different namespaces — an `xmlns` in the XMLNS namespace and one in no
namespace, say — and no XML text can write that pair: a parser refuses the
repeated name. The tree generator makes one or the other, never both, and the
pair is exercised by the unit suite instead.

Following the two subtests above to the letter makes this fail: with the
standard's "generate a prefix" as written (issue 44) 265 of those 3,000 trees
do not come back, and with a prefix kept for its old namespace after a nearer
element has given it another (issues 45 and 75), 498 do not.
