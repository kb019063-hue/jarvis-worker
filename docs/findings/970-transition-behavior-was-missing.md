# Finding 970 — `transition` omitted its fifth longhand

A single-layer `transition` expanded into four CSSOM longhands rather than the
five both references expose, so `transition-behavior` was absent and
`allow-discrete` was refused. Phase 970 adds the longhand and that slice of
the shorthand; twelve declaration-list answers heal with no new disagreement.
[Phase 970](../phases/970-transition-behavior.md) records the independent browser
and jsdom comparisons and the multi-layer, grammar and animation limits.
