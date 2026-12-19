# Finding 1176 — group-rule members were copied onto concrete prototypes

Status: **fixed in Phase 1176**. The browser puts the shared `cssRules`,
`insertRule` and `deleteRule` members on `CSSGroupingRule.prototype`, but the
engine had installed them on selected concrete interfaces and left
`CSSGroupingRule` empty. `CSSMediaRule`, `CSSSupportsRule`,
`CSSContainerRule` and `CSSLayerBlockRule` therefore did not inherit the
shared API from the correct prototype.

The exact browser shape is more nuanced than simply making every rule a
`CSSGroupingRule`. Chromium 158 has an intermediate `CSSConditionRule` for
media, supports and container rules; the condition rules inherit through it.
`CSSLayerBlockRule` inherits directly from `CSSGroupingRule`. `CSSStyleRule`
is instead directly under `CSSRule`, is not an instance of `CSSGroupingRule`,
and owns its own child-list methods. The browser does not expose the old
non-standard `rules` alias on `CSSGroupingRule` either. Chromium also keeps
`conditionText` on `CSSConditionRule.prototype`, rather than repeating it on
each concrete condition rule.

Phase 1176 matches these prototype relationships. The focused suite verifies
those chains, checks that the shared methods live on the expected prototypes
and are inherited by concrete group rules, and exercises insertion/deletion
through them. A `tools/watch/try.sh` comparison of 69 lines found 44
main-vs-browser differences; this head mended all 44 with **0 lost**.

Verification: `make -j2 suite
SUITE=tests/suites/1176-css-grouping-rule-inheritance.cpp` — 1 suite passed;
`make -j2 test` — 1,057 engine suites and 114 cross-origin checks passed.
