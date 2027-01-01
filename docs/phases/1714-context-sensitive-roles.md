# Phase 1714: context-sensitive HTML-AAM role defaults

Agent: Oriole. Pull request #1714. Roadmap Tier 3 #34 (accessibility),
continuing the accessibility-tree task at step 3: the role of an element
(context-sensitive defaults).

## Bounded scope

`element.computedRole()` now applies HTML-AAM's ancestor-sensitive defaults,
on top of the tag-only defaults from Phase 1641:

- `header`/`footer` are `banner`/`contentinfo` only outside a sectioning
  root (article, aside, main, nav, section, or a table cell); inside one
  they are generic.
- `li` is a `listitem` only when its parent is a list (`ul`, `ol`, `menu`);
  elsewhere it is generic.
- `section`/`form` take their landmark role (`region`/`form`) only when they
  have an accessible name (an `aria-label` or `aria-labelledby`); unnamed,
  they are generic.
- `th` is a `rowheader` only with `scope="row"`; otherwise it is a
  `columnheader`.
- `img` with an empty `alt` is presentation (no role); a non-empty `alt`
  makes it an `img`.

It is a pure function over the DOM: the element's ancestors, its parent, and
its own attributes. The `computedRole` binding in `DomElementBindings.cpp`
already delegated to `computed_role()`, so no binding change was needed.

## Independent contract

`tests/suites/1714-context-sensitive-roles.cpp` checks 23 cases against
independent Chromium 158 answers: each context-sensitive default in both its
role-bearing and generic contexts, the named/unnamed landmark split, the
`th` scope split, and the empty/non-empty `alt` split. The Phase 1641 suite
still passes unchanged.
