# Phase 1053: the rest of the host cascade

Phase 1018's watch left three pieces of the host cascade standing on `main`
([task 1018](../tasks/1018-the-rest-of-the-host-cascade.md)); this phase takes
the three the watch measured, and leaves the row open for the † set and the
nesting piece.

## What was wrong

Measured against Chromium 158 by the landing watch (the bounce-5 page of 5,401
script-made hosts, a page of 33 selectors × 4 `@namespace` variants, and a
79-line union page of inheritance, cascade and script shapes):

- a child in the shadow tree inherited nothing from its host in
  `getComputedStyle` — no inherited property, no inline style, no document
  rule for the host reached it;
- a compound of a tree rule that names `:host` reached no tree child
  (`:host .inner`, `:host > .inner`), and `:host(.a) .inner` never asked its
  argument again when the host's features changed — the class went and the
  rule stayed;
- the script matcher had no tree context at all: `matches(':host b')` and a
  query from a tree root answered nothing where the browser walks the tree the
  element or root belongs to.

## What changed

`src/dom/Selector.cpp`: the matcher carries the host of the tree context
(`tree_host`), derived from the subject for `matches()`,
`matching_specificity()` and `matching_specificity_for_pseudo()`, and from the
root a query walks for `select()`. `match_complex` crosses the shadow boundary
only where the next compound to the left names `:host`, and only at the top of
the element's tree — the host is the last candidate of a leftward descendant
walk — and once crossed, the host is the ceiling: nothing left of the `:host`
compound is a candidate, so `body :host .inner` styles nothing, as in the
browser. The general `Pseudo::Host` case now evaluates `:host(…)`'s argument
against the host element (the host-rule path always did; the general one never
asked, which is why bare `:host(.a)` updated on a class mutation and
`:host(.a) .inner` did not).

`src/js/DomStyleBindings.cpp`: `parent_element_of` crosses to the host, and
every walk that now crosses — the font-size link walk, the font-weight step
walk, the inherited-longhand walk, the container-query walk, the out-of-flow
check — computes each ancestor against that ancestor's own tree root and tree
host, tracked while climbing (one tree until the step's held node is the shadow
root it crossed) so a deep document stays linear. A first cut re-derived both
per ancestor and per rule: the engine suite's 20,000-deep chain hung; after
tracking, the same page answers in milliseconds.

## Held against the browser

- the bounce-5 page (23,630 answer lines): `main` differs on 3,438, the mend
  mends 2,067 of them, nothing lost;
- the namespaces page: `main` differs on 105, the mend mends 90, nothing lost;
- the union page: 79 of 79 lines agree, including the ceiling probes
  (`body :host b`, `.outer :host b`, `div :host b`, `html :host b`,
  `body > :host b`, `body :host(.a) b`, `:host(body) b`, `:host b`,
  `:host .inner b`, and the cascade's `body :host .inner`);
- the full engine suite: 969 suites pass, among them the suite of its own
  this task asked for (`tests/suites/1053-the-rest-of-the-host-cascade.cpp`),
  whose rows hold the inheritance, the crossing, the ceiling, the argument and
  the query family to the browser's answers.

## The seventh take: the crossing asks the host question

The landing watch tried this phase's first head alone on `main` and sent it
back: two new pages (a compound that names the host, then a descendant — 922
lines lost) showed the crossing asking the wrong question. It asked whether
the compound *names* the host — any `:host` part — and the browser asks
whether the compound may be *about* the host at all: `:host.c`, `*:host`,
`x-a:host`, `:host:not(.nomatch)` and 23 more compounds are refused outright
by Chromium, and on `main` nothing crossed for them because nothing crossed at
all. The crossing now asks the judgment #1018 made for a rule that ends at the
host (`host_question_compound`: every part a `:host`-family part or an
`:is`/`:where`/`:not` judged branch by branch the same way, at least one
family part answering) — in the rule's sheet, `matches`, `closest` and
`querySelectorAll` alike. The same judgment lets `:is(:host)`-family
compounds cross where the first cut did not, which is why the mended counts
rose past the bounce's (1,058 and 4,433 against its 810 and 4,424).

Rerun on the mended head: `hde` 1,058 mended, LOST 0; `hin` 4,433 mended,
LOST 0; `host`, `namespaces` as they were, LOST 0. The four standing pages
without a shadow tree cannot move: the crossing is behind `tree_host`, which
is null on them, and the suite run above pins the rest.

## The eighth take: the host asked once, not at every ancestor

The watch's lot run failed on time in the two deep-page jobs its own run
skips: `closest()` took the square of the depth — 16 s at 40,000 deep where
`main` takes 2 ms — because the walk up asked the tree's host at every
ancestor, and each ask climbed to the top to find it. The mend is the
threading the walk already had, completed: `closest` derives the host once
and hands it to every step; and `compute_block` takes a `tree_host_known`
flag beside the host — the same device the matcher entry points already had —
because a walk that climbs a document tree derives a *null* host, and a null
that means "not derived yet" would have every step deriving again. The
measurements after: `closest`, `querySelector(All)` and a `getComputedStyle`
of an inherited property each read in milliseconds at 40,000 and 200,000
deep (the page the lot lost, `xml: namespaces looked up from the bottom`,
0.5 s where it ran out of 60); `tools/fuzz/deep_pages.py` as the two jobs run
it — all 165 pages of each kind, dumps and terminal — pass with nothing
failed; and the seven pages of the sixth and seventh takes answer as they
did, LOST 0 of all (`hde2` 717, `hde` 1,058, `hin` 4,433, `host` 2,067,
`namespaces` 90 mended; `sel` and `asel` unchanged, as a no-shadow page must
be).

## What the suite also caught

The 1018 suite's `h58` row named an element nothing ever created, so the
suite's `eval` threw there and every row after it never ran: the tail of that
suite had been passing vacuously since it landed. The row's element is created
now (`treex('h58', ':host(.c){…}')`, the gate's positive case), and the whole
of that suite runs again — its h59–h63 rows included, all green.

## Left open

`:host-context(…)`, `:host:has(…)` (the † set) and `&:host` nesting stay with
the rest of the row. The layout resolver keeps its own `:host` walk (Phase
909's) for paint; it does not cross for a `:host`-rooted compound, and no
answer the watch measures depends on it — a piece for the row's next agent if
the watch ever measures it.
