# Phase 1256 — a rule keeps its style collection

## What was wrong

The collections task left `CSSStyleDeclaration` as a collection unmeasured.
The new probe found `rule.style === rule.style` false in this engine, true in
jsdom 31.0.0 and Chromium 158.0.0. `CSSStyleRule.style` is `[SameObject]` in
CSSOM: returning a new wrapper over shared declarations does not meet it. A
held object, expando or WeakMap key exposed the difference even when the
property values themselves stayed live.

A separate duplicate-declaration probe found the correct winning value in the
wrong index position. That is recorded in its own
[open task](../tasks/1256-duplicate-declarations-keep-their-first-index.md), not
fixed by changing shared parsing/storage in passing. The fixed-question corpus
does not include that known failing parse case, and its empty ledger gains no
debt. No previous question, expectation or floor was removed or weakened.

## What changed

`setup_style_rule`'s style getter uses the
existing `cached` slot mechanism on the owning rule object, just as the
font-face style getter already does. The cache is traced with its owner; no
static/global cache or new ownership mechanism was introduced. Different rules
keep different collections. The held declaration object still reloads on sheet
generation changes and writes through to the rule, including after deletion.

The new suite `a_rule_keeps_its_style_collection` tests identity, writes through
both references, a cssText reset, GC, distinct owners, insertion before a rule
and retention after deleting it. It fails on the base engine's first identity
assertion and passes with the getter change.

Seventeen fixed collection questions are appended per page, on fresh elements
and one short-lived style element. They cover length, indices/item conversion,
index enumeration, update/removal/re-add ordering, cssText and raw attribute
replacement/removal, custom-property case, iterator identity/liveness/permanent
completion, and a held rule-backed style object. Simple longhands avoid turning
this into another shorthand or computed-style inventory lane.

Five new controls protect question coverage, a digest of all previous 200 cases,
mutation scope, detection of the rule identity defect and refusal of a vacuous
throw. The three older preservation digests remain unchanged. A fourth mutation
control snapshots one style collection before appending a property on the
engine-only page; all affected answers must be reported.

## Verification

Base engine: `aaa30ff72636cf440bbd431040d009a020de0646`, saved as
`build/litebird-main-aaa30ff`; fixed engine: that base plus this PR's cached
getter. References: jsdom 31.0.0, Chromium 158.0.0.

| command | result |
| --- | --- |
| original `make diff-collections`, before adding questions | 200 cases, 10,612 graded, 0 disagreements |
| `python3 tools/computed/diff_collections.py --binary build/litebird-main-aaa30ff` | 200 cases, 14,012 graded, 200 disagreements, all `csd-rule-collection`; exits 1 as expected |
| fixed `make diff-collections` | 200 cases, 14,012 graded, 0 excluded/disagreements/unanswered/refusals |
| `python3 tools/computed/diff_collections.py --self-test` | 20/20 controls pass |
| `make diff-collections-mutation` | token moves 81/200 pages; toggle, HTML iterator and style iterator each move 200/200; all four pass |
| `make suite SUITE=a_rule_keeps_its_style_collection` | base fails its first assertion; fixed passes |
| `make -j2 test` | 1,122 suites pass, plus 114 cross-origin checks |

The extra 3,400 answers repeat seventeen questions on 200 pages, not 3,400
independent behaviours. The existing ledger remains empty; its summary comment
and README's graded count are refreshed from `make diff-collections-write`.
README's suite count is untouched.

The existing CSSOM lanes also pass: `make diff-style-api` (4,340 graded, 73
excluded), `make diff-declarations` (5,937 graded, 188 excluded), `make diff-rules`
(7,706 graded, 0 excluded) and `make diff-computed` (2,646 graded, 36 excluded),
all with zero disagreements/unanswered/refusals.

Plain-build checks pass: HTML 1,973/1,973, JS 1,154/1,158 (the existing four
failures), DOM 678/678, URL 1,188/1,188, XML 1,718/1,718 and WPT 9,570/9,824
(only the 254 listed failures). `make diff-trees` passes four 1,500-page runs.
`make diff-xml` with lxml passes 4,000 documents with zero differences and 3,000
round trips with zero losses. Sanitizer/deep/fuzz runs are left to the landing
lot's CI, not claimed as local results.

An independent attached-sheet/inline-style page run by `tools/watch/try.sh`
compares main, the fixed binary and Chromium: **17 lines; main 9 differences,
fixed 1; mended 8, LOST 0**. The remaining difference is the separately tracked
duplicate-parse index order, present on both binaries.

A small repeated-getter check, alone on the machine, runs three batches of
10,000 `rule.style.length` reads with `gc()` before each batch. Each sums to
20,000. Two base controls take 62/55/57 ms and 64/65/67 ms; fixed takes 10/8/8 ms.
This is a narrow allocation-heavy getter measurement, not a page benchmark or
a general engine speed claim. To reproduce, load a page containing
`<style id="sheet">.a { color: red; width: 10px; }</style>` and run this script
with `BINARY --run-script bench.js page.html`, twice for the base binary and once
for the fixed binary:

```javascript
var rule = document.getElementById('sheet').sheet.cssRules[0];
for (var batch = 0; batch < 3; batch++) {
  gc(); var sum = 0, start = Date.now();
  for (var i = 0; i < 10000; i++) sum += rule.style.length;
  console.log('batch=' + batch + ' sum=' + sum + ' ms=' + (Date.now() - start));
}
```

## Still open

The parent task stays open for `FormData`/`FileList`/`DOMRectList`. Duplicate
parse ordering has its new task. These questions do not cover computed style
inventories, shorthand expansion, every rule subclass or cross-realm/reaction
timing; only `CSSStyleRule.style`'s getter changes here.
