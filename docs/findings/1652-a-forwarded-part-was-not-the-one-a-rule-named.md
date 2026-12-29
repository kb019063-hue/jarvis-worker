# A part a host forwarded was not the one a rule named

**Finding 1652.** `exportparts` was parsed and then ignored by the cascade. A document rule
`#outer::part(outside)` never reached a span in the inner shadow tree of `#mid`, though `#mid` had
`exportparts="inner: outside"` and the span had `part="inner"`. The span kept its own colour in both
`getComputedStyle` and the painted list.

The reason: the `::part()` pass (Phase 1569) asked only the element's own host for its part names,
so a name a host forwarded to the tree above was never one the pass looked for. The forwarding is a
chain: a name can be given to the tree that holds a host, and that tree's host can give it on again.
Only the first hop was walked.

The fix (Phase 1652) walks the chain, once per level, and runs the existing pass for each. See the
phase write-up for the files. Verified by `tests/suites/1652-export-parts.cpp`, which shows the three
cases (a same-name forward, a wrong alias that must not match, a two-hop chain) styled as the spec
gives them.

**Still open:** the pseudo-class written after `::part()`, and a nested shadow tree's `::part()`
reaching a host nested in it (see the task `docs/tasks/1569-part-styles-a-shadow-tree-from-the-outer-document.md`).
