# 1053. The walk crossed past the host, and the general matcher never asked the argument

The host-compound crossing of [Phase 1053](../phases/1053-the-rest-of-the-host-cascade.md)
was built twice within the phase, and both cuts failed in ways every page
before them was blind to — the same lesson the watch's bounces have taught
since the third one: the browser's answer is measured, never derived.

The first cut jumped the shadow boundary from any element whose parent node is
the shadow root. Two shapes broke at once, in opposite directions: from a
grandchild, `:host b` matched nothing (the jump only fires where the parent
node is the shadow root, and a grandchild's parent is an element), while after
a jump the leftward walk kept climbing above the host, so the tree rule
`body :host .inner` styled the child where Chromium 158 refuses. Both mends
are one idea: the crossing happens at the top of the element's tree — the host
is the *last* candidate a leftward descendant walk has — and the host is then
the ceiling, because the host's own ancestors belong to the tree the rule
never left.

The second cut was older than the phase: the general matcher's `Pseudo::Host`
case answered `tree_host && &element == tree_host` and never read the
functional argument. The host-rule path (`matching_specificity_for_host`)
always evaluated `:host(…)`'s argument, so bare `:host(.a)` updated correctly
when the host's class changed, and `:host(.a) .inner` — matched by the general
path, which the cascade reads — stayed applied after the class left. The
namespaces page held the six rows that caught it; no page of bare forms could.

Two smaller counts the phase recorded: the first inherited-longhand walk
re-derived the tree root and host per ancestor and per rule, which turned the
suite's 20,000-deep chain from linear to cubic and hung the suite — the root
and host are tracked while climbing now; and the 1018 suite's `h58` row named
an element nothing created, so its `eval` threw mid-way and the tail of that
suite passed vacuously from the day it landed — a suite can be green while
half its rows never run, and only a deliberate failing sentinel in the last
row shows it.
