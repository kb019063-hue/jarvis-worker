# 1090. A host question names the host through its wrappers — and the browser's argument grammar is measured, not derived

[Phase 1090](../phases/1090-host-context-and-host-has-follow-the-browser.md)
mended the host judgment four times, and every one of them was a shape the
first reading of the standard got wrong but one probe against Chromium 158
got right.

**The answer names the host, not the argument.** The crossing gate asks
whether a compound is *about* the host (`host_question_compound` returns 2,
`names`). The first cut set `names` only when the argument of the `:host`
branch *matched* the host's features. Chromium does not ask that: it judges
the branches, and when the compound answers yes *through* a host question the
compound names the host — `:not(:host(.x))` on a host without `.x` styles the
host and crosses for a descendant, where `:not(:host)` (the not unsatisfied
on the host) and `:not(:host(.c))` (the argument matches, the not refuses)
style nothing. Whether the argument matched is the *match* answer; whether a
host question answered is the *naming* answer. They are different booleans,
and only the second decides the crossing.

**The wrapper falls through, the bare universal does not.** `*:host` refuses
outright (the watch's seventh take, Phase 1053) — and `*:is(:host)`,
`*:where(:host)` and `*:not(:not(:host))` style the host and cross. The rule
is not "a universal beside `:host` refuses"; it is "a universal falls through
only when a wrapper is present to judge it branch by branch", the same
branch-by-branch judgment the crossing gate already runs. A real type
(`x-a:is(:host)`) refuses either way.

**The argument grammar of `:host-context` is one compound, and the spec does
not say so.** CSS Scoping 1 writes `:host-context( <selector-list> )`, and a
list-parsing first cut kept `:host-context(.outer, .zz)` and matched it.
Chromium refuses every list (`:host-context(.outer, .zz)` drops the rule
whole), every combinator (`.outer .nomatch`) and every `:has()` — the exact
argument grammar of `:host()`, whose one-compound rule Phase 1018 had already
measured. The pattern repeats: where the standard offers a grammar wider than
the browser implements, the watch's page holds the narrower one, and the
wider one loses rows.

**The walk is flat, not parent-by-parent.** `:host-context` and the
`:host:has` anchor both cross a shadow boundary upward — a nested host
answers through the outer host's light chain — so the walk's step is the
flat-tree parent (shadow root → host → light parent), not the DOM parent;
the first cut climbed `parent_element` and the `:host:has` candidates never
saw the host from inside the tree.

None of these was visible on the pages the phase inherited: the probe page
was written first, Chromium pinned all 18 rows, and the first build agreed on
15 — the three misses were the light-chain anchor walk, caught by the probe
before any watch page saw it. The pages say how many; only the probe says
which truth.

The landing watch's send-back added the fifth, and it is the sharpest of the
five: **the scope of a `:has()` inside a host-naming compound is itself part
of the answer.** The first head asked the shadow tree for every `:has()` of a
compound that names the host, and lost 14 lines of 15,005 for it. Chromium's
rule is narrower and stranger than either obvious reading: the shadow tree is
asked only where the `:has()` stands bare beside a top-level `:host` part —
and even there a sibling step of the relative selector finds nothing, because
the host has no sibling inside its own tree. Put the same question inside an
`:is()` or `:not()`, or name the host through an `:is()` and put the `:has()`
beside it, and the browser asks the host's own light context instead — which
is why `:host:is(:has(.inner))` styles nothing while `:host:has(.inner)`
styles, and why `:host:not(:has(.inner))` styles the host. One scope rule in
three places (the matcher's `Has` case, the judgment's, the sibling step of
`match_has`) turned the page to LOST 0 and mended 375 lines. The lesson the
phase keeps re-learning: a "beside the host" behaviour is not one behaviour
but a family keyed on the exact shape of the compound, and the family's
members disagree with each other — each one is its own measurement.

The watch's second send-back was the mirror of the first: not a question the
phase opened, but one it lit up. `main`'s parser had always taken a `:has()`
inside a `:has()` — the browser refuses the selector (Selectors 4: the
argument of `:has()` holds no `:has()`, through any wrapper) and keeps no
rule of it. On `main` the fault was invisible: a `:host:has()` styled nothing
anyway, so the refused-and-kept rule could not be seen. The moment the bare
`:host:has()` began asking the shadow tree, the kept rule matched and the
host was styled where Chromium leaves it `auto` — 22 lost lines whose every
element is a rule the browser never kept. The mend is a parser rule, not a
matcher one: refuse a `:has()` anywhere inside the argument of a `:has()`,
and the rule the browser refuses is the rule the sheet drops — which mends
`main`'s own rows (the rule-kept and the missing `SyntaxError`) rather than
hiding the fault behind a host judgment that happens not to match.

The watch's third return sharpened where the refusal lives, and the first cut
was wrong in a way only the controls could show: the scan of the parsed
argument refused a nested `:has()` through a forgiving `:is()`/`:where()` —
where the browser drops only that branch and keeps `div:has(:is(p))` — while
`main`'s own `:is()`/`:where()` do not forgive either, so the 18 and 23 lost
lines of `hh` and `hhd` were `main`'s older fault (task 1116) wearing this
phase's clothes. The mend that leaves nothing to move: thread an `in_has`
flag down the parser, fail a `:has()` met inside a `:has()` argument at its
own pseudo, and delete the scan. Then whoever mends task 1116 makes
`:is()`/`:where()` forgiving and the nested-`:has()` branch drops there on
its own — the refusal and the forgiveness meet at the same place, as they do
in the browser.
