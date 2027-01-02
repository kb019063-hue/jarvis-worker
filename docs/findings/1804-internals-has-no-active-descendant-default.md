# Finding 1804: Internals has no element-valued active-descendant default

The existing Element active-descendant accessor resolves host attributes and
explicit references. Eligible ElementInternals objects instead provide string
defaults and shadow-root access, but have no `ariaActiveDescendantElement`
accessor. Assignment currently creates an ordinary expando rather than a
branded, typed default independent of the host's reflection.

Phase 1804 adds that single typed stored default, with weak target ownership,
correctly named branded accessors and atomic nullable Element conversion.
The independent Chromium 158 trial reports 105 snapshots, 95 mended and
zero lost. The new native suite and 1511/1605/1638 regressions pass, including
weak-target expiry and host/self-cycle collection. After reconciliation with
main `6fe8e8b`, these checks pass again, along with 1810/906 and all eight
ordinary corpus/differential targets. The full local native run fails a
different unchanged browser-server history assertion near sandbox headroom;
one isolated pass is not a causal explanation. The separate discovery task
retains that failed-run evidence. Final normal CI and full landing coverage
remain gates, not implied passes from the feature's focused checks.

Scope semantics are not presented as standards agreement: Chromium's getter
returns the assigned private default across documents and disconnected or
shadow trees; published HTML's shared reflection algorithm filters by scope,
and the different same-shadow-including-root proposal 8932 is still an open
draft. This phase follows the measured stored-default behavior, does not
change Element's existing filtering, and leaves upstream scope-policy
convergence explicit in task 1421. jsdom 31 lacks the member and cannot
corroborate it. Arrays, forms, states, computed accessibility and notifications
remain separate work. See [the phase](../phases/1804-internals-active-descendant-default.md).
