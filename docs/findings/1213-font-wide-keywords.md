# Initial and reverted font shorthands missed layout's font cascade

`font:initial` was parsed like a normal font, rather than resetting each
implemented font property. `font:revert` similarly did not restore each
property's UA value, or inherit when the UA had none. The independent
computed-style reader did not reliably reveal the layout font.

Phase 1213 ([phase](../phases/1213-font-wide-keywords.md)) handles those
keywords in layout's font-size prepass and declaration order, including
CSSOM-written longhands and variable fallbacks. Its focused suite passes;
its 8,281-reading browser trial mends 295 and shows two losses reproduced on
main through inherited-font controls. The phase records the controls and the
remaining independent cascade, rectangle and font-subproperty gaps.
