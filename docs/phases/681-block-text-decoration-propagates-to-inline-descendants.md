# Phase 681 — block text decorations propagate to inline descendants

Task: [All three `text-decoration` lines are painted since Phase 217](../tasks/all-three-text-decoration-lines-are-painted-since-phase-217.md). Finding 681.

## 1. What was wrong

CSS Text Decoration 3 requires decorations to propagate to in-flow descendants; this is separate from CSS inheritance. A block could therefore carry `text-decoration: underline solid red` while the computed style of a child `<span style="text-decoration:none">` had no decoration. `collect_items` already preserved decorations from inline ancestors, but the block's style was not available to the painter for those child fragments. Direct text happened to work because generated text styles copied the immediate parent's decoration.

The result was that a child's `none` (or an undecorated inline child) appeared to cancel the block's line, and an outer block's line was lost when its text was inside a nested block container.

## 2. What changed

`PaintCommand::emit_contents` now collects visible decoration origins from the current inline-formatting-context owner and its block ancestors, outermost first. It does this once per formatting context. Each applicable block origin is painted using its original style, so a descendant cannot erase the line or overwrite its colour, thickness, or position. The fragment style is not overwritten, so a child can add a distinct line. The `LineDecorationRun` introduced by Phase 683 paints fragment-style decorations across a line; when one is equivalent to a block origin, the block origin is suppressed for that fragment so it is not painted twice. Duplicate suppression compares rendered color (including `currentcolor`) and font metrics as well as the decoration longhands.

A float, an absolutely or fixed-positioned box, and an atomic inline-block begin a separate propagation scope. The boundary's own decoration can still reach its own contents; decorations outside that boundary cannot.

The Phase 633 inheritance suite now distinguishes propagation from inheritance: an undeclared child, `initial`, and `unset` still have their own computed values, but none of them cancels a block decoration propagated to in-flow text.

## 3. Result

A block underline reaches direct text, inline descendants declaring `text-decoration:none`, and text inside nested blocks. A child can add a distinct line while retaining the block line. The regression suite also verifies that an inline-block, a float, and an absolutely positioned child do not receive the surrounding block's decoration.

## 4. How it was verified

- `make -j2 all && make -j2 test`: **701 engine suites passed**; the cross-origin Window/Location and MessageChannel suite reported **114 checks, 0 failures**.
- `python3 tools/ci/one_suite.py ./build/test_suite` passed suites 681 and 683 alone; related suites 217, 611, 633, and 663 also each passed alone.
- After integrating Phase 683 from current `main`, `make -j2 test`: **704 engine suites passed**, plus **114 cross-origin checks, 0 failures**.
- `make render-conformance`: **73/75** render pages matched (the two recorded known failures), **41/41** body-origin pages, and **45016/45016** canvas `toDataURL` checks.
- `make conformance`: **1973/1973** HTML tree-construction cases.
- `make js-conformance`: **1153/1158 (99.6%)**; `make dom-conformance`: **678/678**; `make url-conformance`: **1188/1188**.
- `make xml-conformance`: **1718/1718** W3C XML cases; 261 canonical forms compared.
- `make wpt`: **9570/9824** subtests passed; all **254** failures were listed, with none unlisted.
- `make diff-trees`: four sets of **1500/1500** generated trees matched corrected parse5.
- With `lxml` installed, `make diff-xml`: **3958/4000** documents agreed with both Expat and libxml2; **3000/3000** XML round trips returned the same tree.
- After the push, `make -j2 asan-suite SUITE=tests/suites/681-text-decoration-propagates-to-inline-descendants.cpp`: **1 suite passed** under AddressSanitizer and UndefinedBehaviorSanitizer.
- `make fuzz`: parser **400** mutations, pipeline **400** runs, XML **600** mutations, media **2400** mutations, **5009** CSS Color inputs, and **2000** Brotli mutations all completed with **0 findings**.

## 5. What is still open

The line-run behavior from Phase 683 applies to decorations already present on fragment styles. A block-origin decoration that reaches otherwise undecorated descendants is still emitted per text fragment; folding propagated origins into line runs was outside this phase. `wavy` decoration is still sampled rather than drawn as a curve.
