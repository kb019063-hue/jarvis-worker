# Phase 1120 — a style rule nested in a style rule is a rule of its own

Row 14 of ROADMAP (Selectors level 4) listed CSS nesting as open, with a nested
rule's `width` ignored. Task: `docs/tasks/1120-nested-at-rules-in-a-style-rule-are-dropped.md`.
The finding that set it out is `docs/findings/1120-nested-style-rules-are-rules.md`.

**What was wrong.** A `{` inside a style rule's block was read as declarations
of the enclosing rule. The nested rule's first property was taken as a name
with a `{` in it and dropped, and the rest of its declarations applied to the
parent. `.p { width: 40px; height: 40px; .c { width: 10px; height: 10px;
background: red } }` painted a red 40 by 10 box for `.p`, nothing for `.c`, and
`min-width`/`max-width` of the nested rule applied to nothing. The script-facing
parser (the CSSOM in `src/js/DomStyleBindings.cpp`, which `getComputedStyle`
reads) had the same gap.

**What changed.**
- `src/css/CssParser.cpp`, `include/litebird/css/CssParser.hpp`: a nested style
  rule is a rule of its own, emitted after the rule that holds it and under the
  same layer and `@media`/`@container` as it. Four shared functions find where a
  nested rule starts (`nested_rule_open_brace`), where its block ends
  (`matching_close_brace`), where a declaration ends (`declaration_end`), and
  resolve its selector list (`resolve_nested_selector_list`): `&` becomes
  `:is(parent)`, and a selector without `&` becomes `:is(parent) child`.
- `src/js/DomStyleBindings.cpp`: `split_nested_style_rules` does the same split
  for the script-facing parser, so `getComputedStyle` and `cssRules` read what
  layout reads.
- Merged `origin/main` (conflicts in `AGENTS.md` and `DomStyleBindings.cpp`,
  resolved by keeping both sides; main's `block_shield` and `code` are used).

**How it was verified.** Each command prints what it printed here.
- `make -j2 test`: `All 1011 engine test suites passed`.
- `make suite SUITE=tests/suites/1120-nested-style-rule-applies-to-its-selector.cpp`:
  `PASSED`. It compares the nested page with the same rules written flat, for
  the bare form, `&.r`, `.c &`, a selector list, a declaration after a nested
  rule, and a rule nested in a nested rule, and checks `min-width`, `max-width`
  through `getComputedStyle`.
- `make reftests`: 502 pairs from 808 pages, 363 agree, 139 disagree. The
  regenerated ledger is byte-identical to the committed one, so no pair changed
  status.
- `make conformance`, `js-conformance`, `dom-conformance`, `url-conformance`,
  `diff-trees`, `diff-xml` (with `lxml` installed): all exit 0. `xml-conformance`:
  `1718/1718`. `wpt`: `9570/9824 subtests pass in 190 files`.
- `python3 tools/ci/check_docs.py --base origin/main`, `check_rows.py`,
  `check_suites.py`, `check_numbers.py`: all 0 failures.
- `make -j2 asan-suite SUITE=tests/suites/1120-nested-style-rule-applies-to-its-selector.cpp`:
  run after the last push; see the PR for its exit line.

**What is still open.** An at-rule written inside a style rule (`@media`,
`@supports`, `@container`) is dropped with its block; measured in the finding.
A custom property whose value holds braces (`--x: { a: b }`) ends its rule
early in the layout parser; the script-facing parser reads it correctly, so the
two cascades disagree. That is a separate bug and gets its own task.
