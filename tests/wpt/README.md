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
`f2b7b7add021b5f40e30c65dd348135058996249` (14 November 2026), unchanged:
268 files, `MANIFEST.txt` has the Git blob id of each as that commit has it,
and the runner checks the files against it before every run. Do not edit a
test. To take a newer copy, replace the files and write the manifest again
from upstream's tree.

| | Files | About |
| :--- | ---: | :--- |
| `domparsing/` | 27 test files, 8 support files | `DOMParser` for XML and HTML (including cross-frame URL and `pushState` provenance), XHTML `innerHTML` / `insertAdjacentHTML` / `createContextualFragment`, the `parsererror` document, CDATA, doctypes, entities, `XMLSerializer`, a round trip |
| `dom/nodes/` | 60 test files, 10 scripts they include | namespaces and names (`createElementNS`, `createDocument`, `createAttribute`, `lookupNamespaceURI`), the attribute methods, CDATA sections and processing instructions, cloning, inserting and replacing children of a document, character data, cross-frame adoption and constructors |
| `css/css-flexbox/parsing/` | 27 test files | the flexbox properties: what values are valid and invalid, what the computed value is, the shorthands and their serialization, `-webkit-` legacy aliases |
| `css/css-grid/parsing/` | 60 test files, 1 metadata file (`WEB_FEATURES.yml`) | the grid track properties, named lines and `grid-template-areas`, the `repeat()` notation including auto-fill/auto-fit, the shorthands and their serialization |
| `css/support/`, `css/css-grid/support/` | 7 support files | what the parsing tests include (`parsing-testcommon.js`, `computed-testcommon.js`, `shorthand-testcommon.js`, `grid-child-utils.js`, three stylesheets) |
| `encoding/` | 34 test files (18 of them `.any.js`), 5 scripts and `.headers` sidecars, 16 resources | `bom-handling`, `remove-only-one-bom`, `utf-32` and `utf-32-from-win1252`, and the `legacy-mb-{japanese,korean,tchinese}` error pages: each test iframes a document in a legacy encoding and reads the text it decoded to, which is the byte-level check on the tables of the Encoding Standard. Since Phase 1328 the script tests too — `TextDecoder`'s arguments, byte-order marks, end of queue, `fatal`, `ignoreBOM`, labels, streaming and the surrogate and mistake vectors, `TextEncoder`'s legacy labels and surrogates, `encodeInto`'s tail, the replacement encodings, the unsupported ones, and `iso-2022-jp` — the half of the suite that calls the browser's own decoder |
| `resources/testharness.js`, `common/subset-tests.js` | 2 | the harness, and the subset runner `big5-decode-extra.html` counts its 2,472 subtests with |
| `dom/common.js`, `dom/constants.js`, `common/` | 5 | what the tests include, and three documents (`blank.html`, `dummy.xml`, `dummy.xhtml`) some load into a frame |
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
page it cannot read: `streams/` wants Web Streams, `idlharness.any.js` wants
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

A run that fails names the first ten failures that are not listed, also
with `--quiet`.

## The failures that are listed

`expected-failures.txt` has every subtest that fails, with a word for why.
The runner fails when a subtest fails that is not listed, and when a listed
one passes, so the list stays what is true today.

**10,123 of 10,384 subtests pass. 261 are listed:** the 7 below from the DOM
suites, the 7 of the encoding suite's script tests (a section of its own,
under this one), and these 247 from the CSS parsing suites.

| Reason | Subtests | What it is |
| :--- | ---: | :--- |
| `grid-resolved-tracks` | 183 | The *resolved value* of a track listing (CSS Grid, "Resolved Value of a Track Listing"): `getComputedStyle` reports the tracks after the grid is laid out — implicit tracks made by positioned items show up, `auto-fit` bands with no items collapse to `0px`, `auto`/intrinsic tracks take their content size. Litebird serializes the specified value today; it has no grid placement and no track sizing, so these cannot pass until it does. 65 of them are newer than the rest: until Phase 72 the two files below a `document.fonts.ready` call (`grid-columns-rows-get-set-multiple.html`, `grid-content-sized-columns-resolution.html`) reported one `(harness)` row each and ran no subtest at all — `document.fonts` is in since then, and their subtests are listed one by one with this word |
| `intrinsic-auto-repeat-lanes` | 64 | `repeat(auto-fill, <intrinsic-size>)` — an intrinsic size inside an auto-repetition. The current Grid 3 draft (21 October 2026) makes that a grid-lanes feature only and says the declaration on a non-lanes grid computes to `none`, which is what Litebird does; these `.tentative.html` tests expect the lanes behavior, resolved against a layout, and are expected to move with the spec |

| Reason | Subtests | What it is |
| :--- | ---: | :--- |
| `test-checks-parent-global` | 1 | `domparsing/innerhtml-05.xhtml` calls `assert_throws_dom('SyntaxError', …)` without `window[0].DOMException` when setting `innerHTML` on an element from `window[0]`. The engine throws `window[0]`'s exception, as browsers do: a node's realm is its document's, so the binding's current realm is `window[0]`'s. The same rule is what `dom/nodes/Document-createElement.html` asks of 240 subtests that name the frame's constructor, and no implementation passes both. See [`docs/findings/68-the-realm-of-a-domexception.md`](../../docs/findings/68-the-realm-of-a-domexception.md) |
| the three below | 6 | Where the test and the standard, or the test and XML, disagree: `serializer-standard-moved` ×2 (the vendored test predates the 2026-09-01 standard change), `serializer-not-well-formed` ×3 (one, the issue-44 attribute case; two, `xml-serialization.xhtml` doctype subtests expecting unquoted `"""` inside a `PUBLIC` literal), `serializer-another-tree` ×1 (issue 45). The section below says which of these is the engine's doing |

### The encoding script tests: five decoder defects, one slow page

Phase 1328 vendored `encoding/*.any.js` and the runner made pages of them: 560
subtests, 553 of which pass. The 7 below do not, and each was measured on its
own through the engine rather than guessed at from the test:

| Word | Subtests | What it is |
| :--- | ---: | :--- |
| `streaming-reprocess` | 2 | A byte that ends an incomplete UTF-8 sequence is not reprocessed until the stream ends. `d = new TextDecoder(); d.decode(Uint8Array.of(0xF0, 0x9F), {stream: true})` is `""` (right), and then `d.decode(Uint8Array.of(0x41), {stream: true})` is `""` where the decoder's algorithms say `"\uFFFDA"`: 0x41 is not a continuation byte, so the standard's UTF-8 decoder emits U+FFFD and puts 0x41 back in the queue. The bytes are not lost — a following `d.decode()` answers `"\uFFFDA"` — so the decoder holds them one call too long: it only re-examines the byte that broke the sequence when the stream ends. The two subtests are `textdecoder-eof.any.js`'s *end-of-queue handling using stream: true* and `textdecoder-mistakes.any.js`'s *stream: utf-8* |
| `argument-conversion-order` | 1 | `decoder.decode(arr, options)` where `options`'s `get stream()` detaches `arr`'s buffer: WebIDL converts the buffer source before the dictionary, so the bytes are taken and the answer is `""`. Litebird throws `TypeError: The provided value is not of type '(ArrayBuffer or ArrayBufferView)'` — it looks at the view after the getter has run. One subtest, `textdecoder-arguments.any.js`'s *array buffer detached during arg conversion* |
| `euc-jp-restore` | 1 | EUC-JP's decoder has a *restore byte* step on its JIS0212 path: the byte that ended a bad sequence leads the next `decode()`. After `new TextDecoder('euc-jp', {fatal: true}).decode(Uint8Array.of(0x8F, 0xA2, 0x20), {stream: true})` throws, `decode(Uint8Array.of(0xA1, 0xA1))` is `" \u3000"` — a space and an ideographic space. Litebird answers `"\u3000"`: the restored byte is dropped. One subtest, `textdecoder-mistakes.any.js`'s *EUC-JP JIS0212 state after a fatal streaming error* |
| `gbk-streaming` | 1 | GBK's decoder is gb18030's with the four-byte form refused, so a lead byte must be held between calls. `new TextDecoder('gbk').decode(Uint8Array.of(0x81), {stream: true})` answers `"\uFFFD"` where it must answer `""`, and the next call answers `"\uFFFD"` where it must answer `"\u4E97"`. The same two bytes in one call decode to `"\u4E97"` (right), and `gb18030` streams them correctly, so it is the `gbk` streaming path's lead byte and not the table. One subtest, `textdecoder-mistakes.any.js`'s *stream: gbk* |
| `iso-2022-jp-state-after-fatal` | 1 | ISO-2022-JP is the one decoder whose state the standard does not clear before a `fatal` error is thrown in streaming mode: after `ESC ( J` puts it in Roman state and `0xFF` makes it throw, a following `0x7E` is U+203E, not U+007E. Litebird's Roman mapping is right — `decode(Uint8Array.of(0x1B, 0x28, 0x4A, 0x7E))` is `"\u203E"`, and a loose decoder keeps the state across the error (`"\uFFFD\u203E"`) — but the decoder that throws has been reset to ASCII. One subtest, `textdecoder-mistakes.any.js`'s *fatal stream: iso-2022-jp* |
| `too-slow-for-the-runner` | 1 | `encodeInto-tail-unmodified.any.js` calls `assert_equals` once per byte the encoder did not write, which is somewhere near two million of them, and this engine's interpreter and harness take about half a millisecond for one: a run with the first 4 of its 70 prefix lengths takes 28 seconds, and the whole page had not finished after 20 minutes, where the runner allows 60 seconds (600 in the sanitizer job). It is a speed boundary and not a behaviour one; the `(harness)` row it reports is the runner's own `TIMEOUT` |

All five decoder defects are open, are not fixed here, and are written up in
[`docs/findings/1328-the-encoding-script-tests-find-five-decoder-defects.md`](../../docs/findings/1328-the-encoding-script-tests-find-five-decoder-defects.md).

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
the Makefile by however many subtests flipped. Editing the vendored file
before upstream lands, or to match a reading the browsers have not agreed
on yet, would put this repository's word against its own manifest rule.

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
