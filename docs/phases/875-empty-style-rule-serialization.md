# Phase 875 — an empty style rule has one space

Phase 853's rule-list differential found `p { }` serialized as `p {  }`:
the writer put a space on both sides of an empty declaration string. The
CSSStyleRule `cssText` getter and the sheet's recursive rule writer each made
that join independently.

## Measurement and change

Chromium 158 and jsdom 31 both answer `p { }` for `p{}`, `div { }` for a
whitespace-only block, `em { }` for a comment-only block, and `aside { }` when
its only declaration is an unknown property. They keep both separators when
the block has a declaration: `strong { color: red; }`. Both also answer
`span { }` for an empty style rule nested in `@media`, `article { }` after
`insertRule('article {}', 0)`, and `p { }` again after removing the last
property or clearing `rule.style.cssText`.

`rule_css_text` now writes the empty style block as ` { }`, but keeps the
existing ` { declaration; }` for a nonempty one. The CSSStyleRule getter uses
that same writer, so direct reads and nested/adopted-sheet serialization do not
have two different joins. This changes style rules only: group-rule formatting,
keyframe serialization, the parser and invalid-declaration grammar are not
fixed here. A group rule's own serialization remains a separate open task.

## Verification

* `make suite SUITE=tests/suites/875-empty-style-rule-has-one-space.cpp`:
  the original engine fails the first empty-rule assertion; the changed engine
  passes the full suite, including mutation and nonempty/nested controls.
* `make diff-rules`: 200 cases, 7,718 graded answers, no exclusions, unanswered
  answers or refusals. On the branch's starting main, 908 disagreements fell to
  870: exactly 38 stale `ruleN:cssText` entries, no new disagreements. They
  include genuinely empty blocks and blocks whose invalid declaration was
  discarded. `tests/computed/rules-ledger.txt` was written from the run.
  `make diff-rules-mutation` perturbed 193 cases and reported every changed
  answer and no others.
* An outside-corpus `tools/conformance/compare_with_jsdom.py` comparison gave
  4/12 lines equal before and 12/12 after. The same 12 cases were separately
  run in Chromium 158 and jsdom 31, which agreed on each line.
