# Phase 1396 — The CSS and paint dumps keep page text on one line

Finding 1396. Phase 1370 made page-controlled comments and processing
instructions show their newlines and tabs visibly (`terminal_safe_line`)
and left the other single-line dump fields open. This phase closes the two
fields the CLI prints itself, in `src/main.cpp`: the `--dump-css`
declaration lines and the `--dump-paint` text field.

## What was wrong

Measured against the unmodified binary:

- `--dump-css`: a custom-property value carrying a literal newline forged
  a line of the dump — `--k2: one` followed by an unindented `two` — and a
  tab in a value passed through raw. Declaration values are page text. A
  property name carrying a newline never reaches the dump (the parser
  drops such a declaration, measured), so the value was the reachable
  half.
- `--dump-paint`: no craft reached a newline or tab inside a `DrawText`
  field. `<pre>` text, a `white-space: pre` span, generated content by
  `\A` and by `\9`, and SVG text are all segmented at the break by layout
  before a paint command exists. The field is still page text embedded in
  one structured line, so it takes the single-line filter by
  construction; the paint checks are a pin on that, not a repair, and are
  recorded as such.

## What changed

- `src/main.cpp`: the three printings — declaration property and value,
  paint text — go through `terminal_safe_line` instead of
  `terminal_safe`, with the reason at each site. Nothing else moves:
  `terminal_safe` itself, and therefore console output, diagnostics and
  every other dump, is untouched, as is every stored value.
- `tools/security/verify_css_paint_terminal.py` (Phase 379's verifier,
  run by `make verify-css-paint-terminal-safety`): the attack page gains
  a declaration value with a newline and a tab, and a `<pre>` with a
  newline. Two new checks fail on the old binary (14/16) and pass here
  (16/16); the probe checks pinning `terminal_safe`'s own tab/newline
  passthrough are unchanged.

Not this phase: the DOM attribute line is Phase 1393's, in flight in
`src/dom/Node.cpp`. The layout dump's `id` and `text="..."` fields
(`src/layout/LayoutBox.cpp`) and the document dump's title
(`src/dom/Document.cpp`) still retain tabs and newlines; their files are
under open pull requests, so they are recorded under Still open rather
than claimed here. Text-node fields keep their newlines deliberately
(Phase 368), and console output is unchanged (Phase 1370).

## Verification

- `make verify-css-paint-terminal-safety`: **14/16** on the unmodified
  binary (exactly the two new CSS checks fail) and **16/16** here.
- `make -j2 test`: **1218/1218** engine suites and **114/114**
  cross-origin checks passed.
- `make -j2 conformance`: **1973/1973**. `make -j2 js-conformance`:
  **1201/1203**, everyday probes **90/90**. `make -j2 dom-conformance`:
  **678/678**, everyday **68/68**. `make -j2 url-conformance`: **1188/1188**.
  `make -j2 xml-conformance`: **1718/1718**. `make -j2 wpt`:
  **10135/10390**, 255 listed, **0 unlisted**. `make -j2 diff-trees`: 6,000
  random pages and fragments, 0 differ. `make -j2 diff-xml`: round trip
  **3000/3000**. `make -j2 security-https`: **71/71** cases, 0 failures.
- Sanitizers: suite `1370-terminal-comment-line-safety` — the library
  consumer of `terminal_safe_line` — alone under ASan+UBSan by
  `make -j1 asan-suite SUITE=tests/suites/1370-terminal-comment-line-safety.cpp`
  (run serially here: two sanitizer compiles side by side OOM-kill this
  sandbox, as earlier phases found; `make asan` itself refuses here), and
  the extended verifier run against the resulting ASan binary passes
  **16/16**, so the changed `main.cpp` lines run under sanitizers too.
- `make -j1 fuzz`: every part clean (parser, media 2,400 cases, colour,
  brotli, network 57 curated + 150 mutations, 0 findings).

## Still open

- The layout dump's `id` and `text` fields and the document dump's title
  still retain tabs and newlines (their files are claimed by open pull
  requests); the DOM attribute line is Phase 1393's.
- The row's other clauses are untouched: the filter assumes a UTF-8
  terminal; other direct terminal writes and terminal input/prompt echo;
  cell-origin rather than pixel clipping; shadow blur.
