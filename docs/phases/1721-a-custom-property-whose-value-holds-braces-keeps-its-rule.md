# Phase 1721 — a custom property whose value holds braces keeps its rule

**Phase 1721, [finding 1721](../findings/1721-the-urls-brace-was-a-block-opener.md).**
The still-open item the 1120 file left to "its own task and pull request"
and ROADMAP.md row 14 (Selectors level 4) lists by name: a custom
property whose value holds braces ended the enclosing rule early in
layout. Phase 1453 had given both parsers the balanced block whole
(`--x: { a: b; c: d }`); what remained was a brace the value scan could
not tell from a block opener — one inside an unquoted `url(` token, one
escaped — in layout's `parse_declaration`, and the mirror-image defects
in the script-facing scans.

## What was wrong

Measured on `main` `02d7671ad` against Chromium 158.0.0.0
(`tools/watch/chrome.sh`), one rule per page, `width/height: 40px` and a
blue background after the declaration under test:

| declaration | Chromium 158 | here before |
| :--- | :--- | :--- |
| `--x: url(a{b);` | box 40×40, blue, `--x` reads `url(a{b)` | no box, transparent, `--x` empty — in both cascades |
| `--x: url({);` | kept whole | lost whole, both cascades |
| `--x: \{;` | kept, following declarations apply | layout lost them; `getComputedStyle` read it right — the cascades disagreed |
| `background: blue url(a{b);` | kept | lost, both cascades |
| `--x: url(a[b);`, `--x: URL(a{b);` | kept, read back | lost, both cascades |
| `--x: url(a(b);` | box kept, `--x` reads empty | lost whole |
| nested `.c { background: url(a{b) red }` | red 10×10 | sizes right, background transparent in both cascades |
| `--x: { a: b };`, `--x: "{}";`, `--x: {};` | kept whole | kept whole |
| `--x: (a{b);` | rule lost, sheet after it lost | rule lost, sheet after it lost |

Root sites, all counting a `{` inside `url(`'s parentheses as a block
opener so no `;` at depth 0 ever ended the declaration:

- `CssParser::parse_declaration` (`src/css/CssParser.cpp`): separate
  counters, but `{` incremented `block_depth` inside any parens, and
  the scan had no escape reading at all.
- `declaration_end` (same file): one depth for `(`, `[` and `{` alike,
  no escapes — used by the CSSOM sheet splitter to slice declarations.
- `parse_declarations` (`src/js/DomStyleBindings.cpp`): a proper
  bracket stack, but it pushed the url's `{` and then read the url's
  `)` as a mismatched closer, marking the declaration unmatched and
  swallowing the rest of the rule.
- The sheet body carve in the same file: `{` inside `url(` pushed a
  nest the rule's own `}` only popped once, so one rule's block ran on
  into the next rules.

## What changed

- `src/css/CssParser.cpp`: a `url_open_bracket` helper (the ident run
  ending at a `(` is exactly `url`, case-insensitive — `myurl(` and
  `url (` are not). `declaration_end` and `matching_close_brace` track
  the url token (only its `)` closes it; everything else inside is
  text) and skip escaped characters. `parse_declaration`'s value scan
  takes an escaped character as text, and inside `url(` depths: a `(`
  opens no nest, `[` and `{` count nothing. `nested_rule_open_brace`
  skips escapes, so `\{` in a value opens no nested rule.
- `src/js/DomStyleBindings.cpp`: `parse_declarations` and the sheet
  body carve push no bracket inside `url_depth > 0`, and a `}` there is
  the token's text, not a stray brace.
- `tests/suites/1721-…cpp`: the url, escape, nested-rule and
  nested-`@media` shapes, the inline-style form, the balanced controls,
  and the bare-parens neighbour both engines drop (kept last in the
  sheet, where Chromium's recovery eats what follows).
- New task row and file (this phase), ROADMAP row 14 updated.

Outside `url(` nothing changes: a `{` in a bare parenthesised value
still loses its rule and what follows it, as Chromium 158 reads it, and
the unbalanced cases (`--x: {;`) still swallow to the end of the block
in both engines.

## How it was verified

- `make -j2 suite SUITE=tests/suites/1721-a-custom-property-whose-value-holds-braces-keeps-its-rule.cpp`
  prints **1 suite(s) passed**. Before the change it failed at the
  first `url(a{b)` row.
- The neighbouring suites pass alone: 1120 (nested style rules), 1322
  (nested at-rules), 1453 (a block a page wrote keeps its semicolons),
  998 (unclosed calc at EOF), 1204 (a declaration whose value holds a
  `var()`), both 1000 `cssText` suites, 1528 (`@supports` bare
  declaration), and the `url(`-bearing 662/231/1056 background and
  content-url suites.
- Chromium 158 probes beyond the suite (`/tmp/probe1721`): the isolated
  cases above, the recovery page where a bad bare-parens rule loses the
  sheet after it in both engines, and the inline-style form.
- The rest of the done list, on this head: `make conformance` 1,973/1,973;
  `make js-conformance` 1,202/1,203 (0 crashes, 0 timeouts);
  `make dom-conformance` 678/678; `make url-conformance` 1,188/1,188;
  `make xml-conformance` 1,718/1,718 (2,585 documents);
  `make wpt` 19,863/20,837 subtests in 513 files, 974 listed failures,
  **0 unlisted**; `make diff-trees` 1,500 trees equal in each of its four
  runs; `make diff-xml` 4,000 documents, 0 DIFFER, 3,000/3,000 round
  trips (lxml from a virtualenv, as on Phase 1631).
- `make -j2 test` in this sandbox: 973 suites passed, then suite 906
  aborted on its time bound (`taken <= allowed`) — it passes alone at
  36 ms of 200 allowed, and first in its stretch. From 906 as a
  `LITEBIRD_SUITE_CUTS` stretch: 175 more passed, then the websocket
  handshake suite threw `std::system_error` spawning a thread — it
  passes first in the next stretch, which runs the last 284:
  973 + 175 + 284 = the binary's 1,432 engine suites, in three
  processes, both aborts the sandbox-timing class the Makefile's
  stretch notes document. The sanitizer build is CI's here (4 GB).

## What is still open

- The readback of a bad-url value: `--x: url(a(b)` reads back empty in
  Chromium 158 (the bad-url token serialises to nothing) and as its
  source text here. The box and the declarations after it agree; the
  token model a faithful serialisation needs is its own work (in the
  task file, as its Still open).
- The 1120 file's depth limit stands, deliberately: 64 nested levels,
  a deeper block skipped whole, because each unresolved level copied
  the parent selector (4,000 unclosed `a {` took 34 s before the cap).
