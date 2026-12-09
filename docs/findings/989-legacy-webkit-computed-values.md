# Finding 989 — legacy WebKit computed values were not mapped

The four independent WebKit properties could return empty computed values for
initial or inherited values and preserve axis aliases instead of their computed
orientations. Phase 989 gives them their initial and inheritance rules and
resolves computed colors and axes. The shared Chromium/jsdom comparison heals
59 browser differences without losing any; the Chromium-only inheritance matrix
heals 140. [Phase 989](../phases/989-computed-legacy-webkit.md) records the
commands, disagreements between references and limits of the change.
