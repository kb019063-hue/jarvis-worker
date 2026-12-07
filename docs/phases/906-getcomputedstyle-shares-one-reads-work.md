# Phase 906 — `getComputedStyle` shares one read's work: each block and each container query's answer is computed once per call

Task: "`getComputedStyle` slows steeply with the number of `@container`
rules: 32 rules and 32 calls take 28 seconds"
(`docs/tasks/895-getcomputedstyle-slows-steeply-with-the-number-of-container-rules.md`;
its row is struck in this pull request). Measured by the landing session on
7 December 2026. Finding 906; agent Whimbrel.

## 1. What was wrong

The computed reader (`src/js/DomStyleBindings.cpp`) answers a
`getComputedStyle` call from `compute_block`: the cascade for one element,
walking every rule of every sheet. For an `@container` rule it calls
`container_rule_matches`, which decides whether the rule applies to the
element. A container query asks about the element's query containers — its
ancestors — and the reader has no size or name for an ancestor until it has
computed that ancestor's block. So `container_rule_matches` walked the
ancestors and called `compute_block` for each; and `compute_block` for an
ancestor walks every rule again, and for each `@container` rule it meets
calls `container_rule_matches` for that ancestor, which walks *its* ancestors.

With R container rules on the page and D ancestors above the element, one
call cost on the order of `R x D x R x D ...` block computations. Nothing was
shared: every rule asked for the same ancestors' blocks over again, and a
block was computed once per rule that asked, per element, per call.

The task's page — 32 boxes in one query container, two more containers beside
it, one `@container` rule per box, 32 calls — and a page with three query
containers nested and the boxes in the innermost, 32 calls, before and after:

| rules | one container, before | after | three nested, before | after |
| :--- | :--- | :--- | :--- | :--- |
| 2 | 6 ms | 3 ms | — | — |
| 4 | 28 ms | 4 ms | 573 ms | — |
| 6 | — | — | 3,636 ms | — |
| 8 | 169 ms | 6 ms | 8,580 ms | — |
| 12 | — | — | 88,434 ms | — |
| 16 | 1,730 ms | 8 ms | (over 300 s) | 14 ms |
| 32 | 21,693 ms | 10 ms | — | 13 ms |
| 64 | — | — | — | 25 ms |
| 128 | — | — | — | 48 ms |

The time grew with a power of the number of rules — about 12× for each
doubling at the top of the first column — and with the depth of the tree. The
landing session measured 27,998 ms for 32 rules on `main` `0c8089e` and
51,514 ms with Phase 876. How it was measured: `build/litebird --run-script
script.js page.html`, where the script is the one in the task's file, with
each of the two engines built by `make -j2 all`.

## 2. What is true

Nothing in the tree changes while one style is being computed: the reader
walks the tree, the sheets and the elements, and returns a `Block`. Two
things follow.

- **A block is a function of the element, the tree it is the top of, and the
  pseudo-element it is for** (the reader has one, `::backdrop`). If it has
  been computed in this call, it is the same block.
- **The answer of a container query is a function of the rule and the
  element.** If this call has answered it, the answer is the same.

Both tables must die with the call. A page changes its tree and its sheets
between calls, and the reader keeps a cached block per element for as long as
`Node::tree_version()` and the style generation are unchanged; a table that
outlived the call would answer from a tree that is gone. So the tables live
in a `StyleRead` owned by the outermost call.

## 3. What changed

All in `src/js/DomStyleBindings.cpp`, after the forward declaration of
`container_rule_matches`:

- **`struct StyleRead`**: two hash tables. `blocks` is keyed by
  `{element, root, pseudo-element}` and holds `Block`s; `queries` is keyed by
  `{rule, element}` and holds `bool`s.
- **`thread_local StyleRead* active_read`** and **`class ReadScope`**: the
  outermost `compute_block` or `container_rule_matches` sets `active_read` to
  a `StyleRead` it owns and clears it when it returns; a call inside one finds
  `active_read` set already and shares it. It is `thread_local` because a
  realm's reader can run on another thread than the one that called it; a
  `thread_local` pointer does not make the tables thread-safe and is not
  meant to — a read is one thread's.
- **`compute_block`**: looks its key up first and returns the stored block on
  a hit; on a miss it computes as before and stores. Nothing of the cascade
  below it changed.
- **`container_rule_matches`**: looks its key up, and on a miss calls
  `container_rule_evaluates`, which is the old body of the function, and
  stores what it answers.

`tests/suites/906-getcomputedstyle-with-many-container-rules.cpp` is the
suite: the answers of a page whose 32 rules share their work, in both
readers, and each of the eight conditions alone; the order of the rules,
at-rules inside at-rules, a container that is not its own query container,
inheritance; two boxes in two containers; every kind of change a page makes
between two reads (a container's width, its `container-name` and
`container-type`, `sheet.disabled`, a sheet added and removed, a class, a
width in `em`, a box moved to another container, 200 reads of one element);
a pseudo-element's block; and the time 32 calls take for 2, 4, 8, 16 and 32
rules on the task's page and 4, 8, 16 and 32 on the nested one, with the
answers checked as they are timed.

The suite's first draft failed on the fixed engine, in two ways, and the
engine was right both times:

- the pages gave every `div` a colour of their own and the draft expected the
  user-agent sheet's `rgb(34, 34, 34)` for a box no rule colours; a `div` rule
  is an author rule, and the draft's expectations were changed to
  `rgb(0, 0, 0)`;
- after the containers were narrowed and widened the draft went on expecting
  the narrowed answers. That was the draft forgetting to reset its own
  expectations, not a stale answer of the engine: the same rows passed
  when the draft's section ran alone and after a 32-rule read.

A third failure was the harness, not the engine: `TestPage` loads its page
twice and `document.head` is the first page's, so a sheet appended to it is
listed first in `document.styleSheets` and loses to the page's own sheet at
equal specificity. The suite appends its sheets to the parent of the page's
own `<style>`.

## 4. Verification

- `make -j2 all`: exit 0.
- `make -j2 suite SUITE=tests/suites/906-getcomputedstyle-with-many-container-rules.cpp`:
  PASSED, exit 0.
- The suite was made to fail first: with `src/js/DomStyleBindings.cpp` taken
  back to `main` (`e08f7918`) and the engine rebuilt, a copy of the suite with
  4 rules where the suite has 16 and 32 — `main` takes more than ten minutes
  on the nested pages with 16 and 32 rules — gives every answer of sections 1
  to 5 as the fixed engine does, and fails in section 6: `32 calls with 16
  rules took 1728.62 ms, more than 900 ms`, `Assertion 'taken <= allowed'
  failed`, signal 6, exit 2. The "before" numbers of §1 are from that build.
- The answers of the fixed engine are the answers of `main` wherever `main`
  finishes: nine page probes run on both builds agree on every answer (the
  probe of 16 nested rules printed nothing on `main` in ten minutes).
- The ten gates, on the head with `main` `f6d5bcee` in it: `make test` — all
  875 engine test suites, and the cross-origin suite's 114 checks with 0
  failures; `make conformance` — DOM tree construction 1973/1973; `make
  js-conformance` — 1154/1158, 0 crashes and 0 timeouts; `make
  dom-conformance` — 678/678; `make url-conformance` — 1188/1188; `make wpt`
  — 9570/9824 subtests in 190 files, 254 failing as listed; `make diff-trees`
  — 1500/1500, 0 differ; `make reftests` — 502 pairs from 808 pages, 336
  agree, 166 disagree, 0 ungraded; `make security-websocket` — 66 checks, 0
  failures; `make diff-selectors` — 18/18 controls, 5542 questions, 0
  disagree. Every one of them exits 0.
- They were run twice before, on the head with `main` `e08f7918` in it and on
  the head with `main` `9b02e430` in it, with the same numbers. Between the
  two, `main` moved by two merges (#898 and #913) and a watch; between the
  second and the third, by five merges (#883, #884, #899, #904, #915) and a
  carry of #870, which do change the engine — `src/js/DomStyleBindings.cpp`
  among them, away from this phase's lines.
- The lanes `main` gained on 7 December, all exit 0: `make diff-selection` —
  200 cases, 4239 graded answers, the ledger's 632 lines exact; `make
  diff-selection-mutation`; `make diff-collections` — 200 cases, 4412 graded
  answers, the ledger empty; `make diff-collections-mutation`; `make
  verify-svg-ctm` — SVG getCTM: 43/43 match Chromium.
- `python3 tools/ci/check_docs.py --base origin/main` and
  `python3 tools/ci/check_suites.py`: 0 failures.
- `make -j2 asan-suite SUITE=tests/suites/906-getcomputedstyle-with-many-container-rules.cpp`:
  PASSED, exit 0 — on the engine and the suite as they were before `main`
  `f6d5bcee` was merged in. CI's sanitizer jobs run on the head this pull
  request lands with.

## 5. What is still open

- **A call still walks every rule of every sheet for every element it is
  asked about**, and every `@container` rule is still asked for every element
  whose block is computed. The sharing makes the cost of one call linear in
  the size of the page; it does not make it cheap. A page with 128 rules and
  32 boxes takes 48 ms for 32 calls.
- **A read's tables hold every block computed for it**, and a block holds
  every declaration that applies to an element. A script that reads the style
  of every element of a large document — tens of thousands of elements — in
  one `getComputedStyle` call per element makes each call keep its own
  tables; the memory of one call is released when it returns, as the reader's
  cache of a block per element is not.
- **The cascade that paints has the same shape of work and does not share
  it**: `--dump-paint` of the task's page takes 0.01 s, so it has not been
  measured with 32 rules and three nested containers, and nothing here
  changed it.
- Everything Phase 876 left open about container queries is still open
  (`docs/phases/876-a-container-query-prelude-is-read-whole.md`, §5): a
  feature of the block size, style and scroll-state queries, `em` and `rem`
  in a condition, `var()` in a condition, the `container` shorthand without
  a `/`, the container's size and names where Phase 845's fast path reads
  them, a host's `container-name` inside its shadow root, and the computed
  `container-name` when the shorthand and the longhand are both declared.
