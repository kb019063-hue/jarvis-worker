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
- the general `Pseudo::Has` case takes the `:has()` candidates from the
  element's shadow tree when the element is the tree's host (`match_has`
  grows a subtree parameter), and the index-0 anchor walk climbs flat — the
  candidates of `:host:has(.inner) b` are the tree's elements, never the
  host's light children;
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
  mended), hde 380 → 4 (376), hin 302 → 292 (10), hde2 1,111 → 0 (1,111) —
  1,846 mended, LOST 0**;
- the probe page (`watch-pages/hq.html`, 18 rows) byte-agrees with Chromium
  158, as do four probes taken while mending (`hq2`–`hq7` in the workspace's
  `watch-pages/`, saved as `.chrome` captures): the host-itself, ancestor,
  crossing, nested-host, wrapper, `:not`-naming, specificity and
  one-compound-argument rows;
- the engine suite: **998 suites pass**, among them this phase's own
  (`tests/suites/1090-host-context-and-host-has-follow-the-browser.cpp`, 46
  rows over the eight blocks above);
- the deep-page gates, `python3 tools/fuzz/deep_pages.py --binary
  build/litebird --runs dumps --jobs 1` and `--runs terminal --jobs 1`:
  165 runs over 165 pages at depth 200,000, **0 failed** in both.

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
