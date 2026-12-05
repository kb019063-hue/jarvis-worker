# `margin-block`, `margin-inline`, `padding-block` and `padding-inline` do not expand to computed longhands

**Done in Phase 809** ([phase](../phases/809-logical-margins-and-padding-map-to-physical-computed-sides.md),
[finding](../findings/809-logical-margin-and-padding-aliases-share-computed-sides)).
jsdom 31.0.0 and Chromium 158.0.8127.0 agree that
`margin-block: 5px 6px` supplies `margin-block-start: 5px` and
`margin-block-end: 6px`, and that the same one- or two-value expansion applies
to `margin-inline`, `padding-block` and `padding-inline`. The mapped physical
partners follow the computed writing mode and `direction`; in horizontal LTR,
for example, `margin-inline: 7px 8px` gives left `7px` and right `8px`, while
RTL reverses those partners without changing the logical values. Previously
Litebird echoed each shorthand but left its logical longhands and physical
partners at `0px`.

`src/js/DomStyleBindings.cpp` now expands the four axis shorthands into their
logical longhands in stylesheet and inline declarations. Computed shorthand
values serialize from those computed longhands, including values that resolve
through the physical/logical alias cascade. The CSSStyleDeclaration setter
and serializer use the same two-side expansion. The fix is CSSOM-only; it
makes no layout claim and preserves Phase 809's longhand mapping and cascade
behavior.

## Verification

```
make -j2 suite SUITE=tests/suites/809-logical-margins-and-padding-compute-their-physical-partners.cpp
one_suite: 1 suite(s) passed, each alone: logical_margins_and_padding_compute_their_physical_partners
make -j2 suite SUITE=tests/suites/809-logical-margin-padding-shorthands-do-not-expand.cpp
one_suite: 1 suite(s) passed, each alone: logical_margin_and_padding_axis_shorthands_expand_to_physical_computed_values
make diff-computed
200 cases, 2646 graded answers, 36 excluded, 83 disagreements, 0 unanswered, 0 refusals
ledger    83 line(s); 83 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

The focused suite covers the four shorthands, one- and two-value forms,
horizontal LTR/RTL, vertical-rl and vertical-lr, physical partners,
stylesheet and inline declarations, CSSStyleDeclaration writes, alias order,
and `!important`.

## Files

`src/js/DomStyleBindings.cpp`,
`tests/suites/809-logical-margin-padding-shorthands-do-not-expand.cpp`.

## Described in

CSS Logical Properties and Values 1 §2.2; jsdom 31.0.0 and Chromium
158.0.8127.0 reference probes.
