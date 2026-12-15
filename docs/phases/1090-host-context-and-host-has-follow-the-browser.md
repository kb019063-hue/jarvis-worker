# Phase 1090: the host question names the host, and `:host:has` asks the tree

Task [1018](../tasks/1018-the-rest-of-the-host-cascade.md) kept one piece of
the host cascade after [Phase 1053](1053-the-rest-of-the-host-cascade.md): the
† set — `:host-context(…)` matched no host at all, and a `:has()` beside a
`:host` was a question the host judgment refused. This phase takes the † set
and the two shapes the watch's pages held beside it. `&:host` stays out: a
nesting feature, the task's own last bullet.

## What was wrong

Measured against Chromium 158 with `tools/watch/try.sh` on the watch's four
standing pages (host 23,630 answer lines, hde 12,361, hin 10,229, hde2 31,201):

- `:host-context(…)` answered nothing anywhere: the parser took it for a
  state nothing is ever in (`Pseudo::Never`), so no host, no tree element and
  no nested host was ever styled by it;
- `:host:has(…)` styled nothing: the host judgment refused any compound whose
  `:host`-family part carried a `:has()`, where the browser asks the `:has()`
  over the shadow tree's elements — never the host's light children — and
  lets the compound cross to the tree's descendants;
- a `:not()` whose branches answer through a host question never named the
  host: the judgment set `names` only when the argument *matched*, so
  `:not(:host(.x))` — the host not being of `.x`, which is the not satisfied —
  answered without naming, and neither the host nor a tree child was styled,
  where the browser styles both;
- a universal type beside a *wrapper* of the host parts (`*:is(:host)`,
  `*:where(:host)`, `*:not(:not(:host))`) refused with the bare family
  (`*:host`, which does refuse), where the browser judges the wrapper's
  branches and styles the host and the tree child;
- the argument of `:host-context` was parsed as a whole selector list, where
  the browser takes one compound, as `:host`'s: a list, a combinator
  (`.outer .nomatch`) and a `:has()` in it are no selectors, and the sheet
  keeps no rule of them.

## What changed

`src/dom/Selector.cpp` and `include/litebird/dom/Selector.hpp`:

- the parser takes `:host-context( <compound-selector> )` — one compound, no
  `:has()`, no list, no combinator, exactly `:host`'s argument grammar — into
  a new `Pseudo::HostContext` part (`dir`/`state` keep their "never matches");
- the matcher walks the **flat tree**: a `flat_parent_element` crosses the
  shadow boundary upward (a `ShadowRoot`'s parent is its host, the host's
  parent is its light parent), and `host_context_list_matches` asks the
  argument of the element itself and of every flat ancestor — so the host
  answers its own class, a light ancestor answers, a nested host answers
  through the outer host's light chain, and a tree element answers on its own
  chain, which is why `:host-context(.outer) .inner` crosses;
- the general `Pseudo::Has` case asks the shadow tree only where the
  `:has()` stands bare beside a top-level `:host`/`:host-context` part of its
  compound; the candidates are then the tree's elements (a `subtree`
  parameter of `match_has`), the index-0 anchor walk climbs flat, and a
  sibling step of the relative selector names no candidate — the host has no
  sibling inside its own tree. A `:has()` inside an `:is()`/`:where()`/`:not()`,
  or beside a host named through an `:is()`, is asked of the host's own light
  context like any other element's, where the tree's `.inner` is not: the
  landing watch's send-back page held all six shapes (`:host:has(+ .next)`,
  `:host:has(~ .next)`, `:host:is(:has(.inner))`, `:host:where(:has(.inner))`,
  `:is(:host):has(.inner)`, `:is(:host, .wrap):has(.inner)`) styling the host
  where the browser leaves it alone, and `:host:not(:has(.inner))` styling
  nothing where the browser styles it — the judgment's `Has` branch takes the
  same scope rule;
- the judgment's `Not` branch sets `names` when the not answers yes through a
  host question — the answer names the host, whatever the argument did
  (`:not(:host(.x))` styles, `:not(:host)` still refuses, `:not(:host(.c))`
  refuses through its argument);
- the judgment's universal rule falls through only when a wrapper
  (`:is`/`:not`) stands beside it: `*:is(:host)` styles and crosses, `*:host`,
  `*:host(.c)`, `*:host:not(.z)`, `:is(*:host)` and a real type beside the
  family keep refusing.

## Held against the browser

- the four standing pages, `TRY_LOT=build/litebird bash tools/watch/try.sh
  /tmp/PAGE` against `main` (`5da8354b`): **host 1,371 → 1,022 differ (349
  mended), hde 380 → 4 (376), hin 302 → 292 (10), hde2 1,111 → 0 (1,111)**;
- the landing watch's send-back page `hq` (15,005 lines, 124 selectors ×
  three sheets × four dependent states): **main differs on 560, this head on
  185 — 375 mended, LOST 0**, its second `hq2` (23,049 lines, 134 selectors
  new, six dependent states): **main 524 → this head 174 — 350 mended,
  LOST 0**, its `hh` and `hhd` (309 and 127 lines, the nested-`:has()`
  question and its controls): **15 mended, LOST 18 and 23, all the
  forgiving-`:is()` rows that task 1116 holds**; and the watch's own neighbour
  pages hold: Junco's
  correlated-states page (361 lines) **94 → 0** and the `:has` neighbour
  `near` (1,751 lines) **0 → 0**;
- the probe page (`watch-pages/hq.html`, 18 rows) byte-agrees with Chromium
  158, as do four probes taken while mending (`hq2`–`hq7` in the workspace's
  `watch-pages/`, saved as `.chrome` captures): the host-itself, ancestor,
  crossing, nested-host, wrapper, `:not`-naming, specificity and
  one-compound-argument rows;
- the engine suite: **998 suites pass**, among them this phase's own
  (`tests/suites/1090-host-context-and-host-has-follow-the-browser.cpp`, 62
  rows over the ten blocks above);
- the deep-page gates, `python3 tools/fuzz/deep_pages.py --binary
  build/litebird --runs dumps --jobs 1` and `--runs terminal --jobs 1`:
  165 runs over 165 pages at depth 200,000, **0 failed** in both.

## The send-back: the shadow tree is asked only for a bare `:has`

The landing watch took the first head alone on `main` and sent it back with a
page of its own (`hq`, its generator is in the workspace's `watch-pages/`):
14 lines lost of 15,005. The rule the page holds: the shadow tree is the
candidate scope of a `:has()` only when the `:has()` stands bare beside a
top-level `:host`/`:host-context` part of its compound — there a sibling step
of the relative selector names nothing, because the host has no sibling
inside its own tree, and `:host:has(+ .next)` for a light sibling styles
nothing. Everywhere else in a host-naming compound the `:has()` is asked of
the host's own light context, like any other element's: `:host:is(:has(.inner))`
and `:host:where(:has(.inner))` (the `:has()` inside a wrapper),
`:is(:host):has(.inner)` and `:is(:host, .wrap):has(.inner)` (the host named
through a wrapper) style nothing, and `:host:not(:has(.inner))` styles the
host, because the light context has no `.inner` and the not is satisfied.
The mend is one scope rule in three places — the matcher's `Has` case, the
judgment's, and the sibling step of `match_has` — and the page went to LOST 0
with 375 lines mended.

## The second send-back: the argument of a `:has()` holds no `:has()`

The landing watch came back once more with `hq2`, and the 22 lost lines are
one thing again: a `:has()` inside the argument of a `:has()` — bare
(`:host:has(:has(.inner))`), on a compound of the argument
(`:host:has(.wrap:has(.inner))`) and inside a wrapper of the argument
(`:host:has(:not(:has(.inner)))`). Chromium 158 refuses such a selector: the
sheet keeps no rule of it and `querySelectorAll` throws `SyntaxError`. The
parser had been taking the nesting (a fault of `main`'s, kept by this phase's
first two heads): the rule survived, and where `main`'s `:host:has()` styled
nothing — so the host stayed `auto` as the browser's does — this head's bare
`:host:has()` asked the shadow tree, matched, and styled the host. The mend
the send-back asked for and got: the parser refuses a `:has()` anywhere in
the argument of a `:has()`, at any depth through the `:is()`/`:where()`/`:not()`
of the argument (`list_holds_has` walks the parsed list), which is also the
browser's rule for the sheet in general — `hq2` went from 22 lost to
**LOST 0 with 350 mended**, the rule-kept and SyntaxError rows of `main`
included.

## The third return: the refusal is the parse's, and the browser forgives a wrapper

The watch's third look added `hh` (what the nested-`:has()` refusal changed,
44 selectors) and `hhd` (its controls), and held the second mend's answer
against the browser's on two of its rows: `div:has(:is(p, :has(span)))` — the
browser *forgives*, drops the invalid branch inside the `:is()` and keeps
`div:has(:is(p))`; through `:not()`, which forgives nothing, the whole
selector drops, and there the refusal is right. The first cut of the refusal
was a scan of the parsed argument (`list_holds_has`), which refused the whole
selector through the forgiving wrappers too — the 18 lines of `hh` and 23 of
`hhd` lost, all of them the fault that task
[1116](../tasks/1116-is-and-where-do-not-forgive.md) holds on `main` (`:is()`
and `:where()` do not forgive), seen through the door this phase opened. The
mend the return asked for: the refusal is made where the inner `:has()`
stands — the parser threads an `in_has` flag from the argument of a `:has()`
into the lists of its compounds and of the `:is()`/`:where()`/`:not()` inside
it, and a `:has()` met with the flag set fails at its own pseudo. `hh` and
`hhd` then lose what `main`'s code loses and nothing else (18 and 23, whose
mending belongs to task 1116), `hq2` holds at **LOST 0 (350 mended)**, and
`list_holds_has` is gone.

## What is still open

On the standing pages the leftovers are pre-existing on `main` and none of
them is the † set: the host page's "host box" paint rows (`x-a:host {
margin-left }`, the paint side of the cascade), `@scope (:host)` (the scope
root question), the `&` nesting rows, the `::slotted` rows and the
`:not(:host)` rule styling a *slotted* light child (a slotting interaction —
the browser styles it only when a slot renders the element, and only under a
bare `:not` subject); `hin`'s slotted `font-size` rows; `hde`'s four
`querySelectorAll`-from-a-tree-root rows. The task's `&:host` bullet stays:
the stylesheet parser drops every `&` rule, and that is nesting, not the host
cascade.
