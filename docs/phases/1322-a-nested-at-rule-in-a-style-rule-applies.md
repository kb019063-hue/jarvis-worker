# Phase 1322 — a nested at-rule in a style rule applies what it holds

Row 14 of ROADMAP (Selectors level 4) listed nested at-rules as open: a
`@media`, `@supports` or `@container` written inside a style rule is dropped
with its block. Task:
`docs/tasks/1120-nested-at-rules-in-a-style-rule-are-dropped.md`, the at-rule
case Phase 1120 left. The finding that set it out is
`docs/findings/1322-a-nested-at-rule-in-a-style-rule-is-dropped-with-its-block.md`.

**What was wrong.** Phase 1120 made a nested style rule a rule of its own. An
at-rule nested the same way fell through the same gate as a selector: its
prelude `@media (min-width: 1px)` was resolved as a selector list, resolved to
nothing, and the rule whose body held the block dropped it whole. The block's
declarations applied to nobody and its nested rules resolved against no parent.
`.p { width: 40px; height: 40px; @media (min-width: 1px) { background: blue;
.c { background: red; width: 10px; height: 10px } } }` painted a plain 40 by 40
box and nothing for `.c`. The script-facing parser
(`split_nested_style_rules` in `src/js/DomStyleBindings.cpp`) skipped the block
whole before it even looked inside, so `getComputedStyle` agreed with layout in
seeing nothing.

**What changed.** CSS Nesting's own model: a conditional at-rule nested in a
style rule makes no rule of its own — its block's declarations and nested rules
are the rule that holds it's, gated on the condition (a nested declarations
rule and nested rules on `&`).
- `src/css/CssParser.cpp`, `include/litebird/css/CssParser.hpp`: the shared
  `nested_at_rule_prelude` splits `@keyword rest` out of the prelude. In
  `parse_rule_body` an at-rule's condition goes on the rules its block
  flattens to — `@media` and `@container` onto the rule's condition vectors
  (what the top level's `active_media`/`active_container` already carry,
  outermost first), `@supports` asked at parse time as the top level asks it,
  and any other at-rule dropped with its block as before. The block is read
  with the enclosing rule's selectors as its subject: every declaration run in
  it is a declarations rule of its own in `m_nested_rules` (so source order
  decides a tie against the items it sits between), and a nested style rule in
  it resolves against the same nesting parent, carrying the conditions.
  The stylesheet loop now *prepends* the block's own queries to what a rule
  carries instead of overwriting them.
- `src/js/DomStyleBindings.cpp`: `split_nested_style_rules` builds the same
  shape for the CSSOM: a nested at-rule becomes a group `SheetRule` of the
  kind the sheet's own are (`Media`/`Supports`/`Container`, the condition in
  `media_text`/`supports_text`/`container_text`) with its block's split in
  `children`, nested where it was written. A run of declarations after the
  first nested item is now a declarations rule of its own at its source place
  — `late_declarations` is gone — and `consider_style`/`consider_host` ask a
  nested group as `walk` asks the sheet's own, at any depth. `cssRules` still
  counts the rule that holds the nesting alone, and its `style` still holds
  what it declares before the first nested item.
- `tests/suites/1322-a-nested-at-rule-in-a-style-rule-applies.cpp`: the suite,
  which asks both cascades (the computed style's own and the one that lays
  out, through the rect).

**How it was verified.** Each command prints what it printed here.
- `make -j2 test`: `All 1160 engine test suites passed successfully!` (1159
  before this phase's suite).
- `tools/watch/try.sh /tmp/w1322/p1322`, Chromium 158.0.0 as the reference:
  `18 lines; differ from the browser: main 13, with it 0; mended 13, LOST 0`.
  The 13 mended lines are the nested at-rule's declarations, a nested rule in
  one (its colour, its width and its rect), `@supports` and `@container`
  forms, a group in a group, the source-order tie where the nested at-rule is
  written after the declaration it loses to (a rule of its own), and the
  layout width of a nested `@media { width }`. The 5 lines both engines agreed
  on are controls: a media query that does not hold, an `@supports` that does
  not hold, a nested rule in a query that does not hold, a late declaration
  after a nested at-rule (source order keeps it), and its width twin.
- `make asan-suite SUITE=tests/suites/1322-a-nested-at-rule-in-a-style-rule-applies.cpp`:
  `PASSED`.

**What it does not do.** A nested `@layer` still drops with its block (the
task named `@media`, `@supports` and `@container`; a nested layer is a layer
question of its own). The 64-level nesting cap of Phase 1120 still skips a
deeper block whole. The layout parser's custom-property brace bug (`--x: {
a: b }`) is still its own task, as the task file says.
