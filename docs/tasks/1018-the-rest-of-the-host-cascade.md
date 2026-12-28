# The rest of the host cascade

What the landing watch's page of 10 December 2026 still finds around Phase
1018's mend ([task 923](923-getcomputedstyle-does-not-apply-a-host-rule-to-the-host.md),
struck by [#1018](https://github.com/kb019063-hue/jarvis-worker/pull/1018)):
1,760 hosts made by script, each with one rule in its tree's sheet, asked of
Chromium 158 — of the 7,779 answers the page takes, main differs on 2,215 and
#1018 leaves 1,188. Phase 1018 took 1,027 of them (the `:host` rule that
names the host) and lost none; the rest stand on `main` as they stand with
#1018, and each is its own piece:

- ~~a child in the shadow tree does not inherit from its host in
  `getComputedStyle` — every `inner` line of an inherited property (the tree's
  `<b class=inner>` inside `<x-a>` reads the body's colour where the browser
  reads the host's)~~ — **done in Phase 1053**
  ([phase](../phases/1053-the-rest-of-the-host-cascade.md),
  [finding](../findings/1053-the-walk-crossed-past-the-host-and-never-asked-the-argument.md)):
  `parent_element_of` crosses to the host and every inheritance walk computes
  each ancestor against its own tree root and tree host (suite
  `1053-the-rest-of-the-host-cascade.cpp`, rows `n1`–`n5`);
- ~~`:host .inner` and `:host > .inner` do not reach the child: a `:host`-rooted
  compound matches nothing in the computed cascade, where in the browser the
  rest of the compound is matched against the child from the host~~ — **done in
  Phase 1053** (same phase and finding): the cascade's matcher carries the tree
  host, crosses only for a compound that names `:host` and only at the top of
  the element's tree, and the host is then the ceiling — `body :host .inner`
  styles nothing, `:host(.a) .inner` asks its argument again when the host's
  features change (rows `n6`–`n11`);
- ~~`:host-context(…)` does not match the host (it needs the nearest shadow-host
  ancestor); `:host:has(.inner)` and `:host:has(*)` style the host in the browser
  and not here — a `:has()` beside a `:host` is a question about the tree this
  engine's host judgment does not ask, uncounted by the watch (as on `main`) and
  left with the rest of the † set~~ — **done in Phase 1133**
  ([phase](../phases/1133-host-context-and-host-has-follow-the-browser.md),
  [finding](../findings/1133-a-host-question-names-the-host-through-its-wrappers.md)):
  the parser takes `:host-context( <compound-selector> )` — one compound, no
  list, no combinator, no `:has()`, as the browser takes it — and the matcher
  asks it over the flat chain (the host itself, a light ancestor, a nested host
  through the outer host's light chain, a tree element on its own chain);
  the `:has()` beside a `:host` asks the shadow tree's elements and the
  compound crosses to the tree's descendants; a `:not()` answered through a
  host question names the host (`:not(:host(.x))` styles and crosses), and a
  universal beside a *wrapper* of the host parts falls through
  (`*:is(:host)` styles, `*:host` refuses); a `:has()` of a host-naming
  compound asks the shadow tree only where it stands bare beside a top-level
  `:host`, and of the host's light context everywhere else; the argument of a
  `:has()` holds no `:has()`, refused where the inner one stands (the 18 and
  23 rows of the watch's `hh`/`hhd` that still differ are the forgiving-
  `:is()` rows of task 1116, not this mend's). 2,695 answers mended over the
  watch's pages, the landing watch's send-back pages `hq`, `hq2`, `hh`/`hhd`
  and the neighbours, LOST 0 (suite
  `1133-host-context-and-host-has-follow-the-browser.cpp`);
- ~~`matches()` and `querySelector` throw `SyntaxError` where the browser
  answers: `el.matches(':host')` on the host is `false` from the document and
  `:not(:host)` matches the elements that are not hosts, inside a tree and
  out~~ — **done in Phase 1053** (same phase and finding): the script matcher
  derives the tree context from the element it is asked of, or from the root a
  query walks; `matches(':host b')` from a grandchild answers `true`,
  `body :host b` `false`, and a query from a tree root finds the crossed match
  (rows on the `matches`/`querySelector` family);
- `&:host` in the tree's sheet: the browser keeps the rule (CSS Nesting's
  parent selector, with no nesting context here), this engine's stylesheet
  parser drops every `&` rule — the host's own computed answers agree either
  way, and only the `cssRules` count differs. A nesting feature, not a host
  one.

## Files

`src/js/DomStyleBindings.cpp` (the cascade `getComputedStyle` reads), `src/dom/Selector.cpp`
(the script matcher the computed cascade's selectors are), `src/css/StyleResolver.cpp`
(where layout applies a host rule, for the same matching), a suite of its own.

## Described in

CSS Scoping 1 §3.2 (`:host`, `:host()`, `:host-context()`), §3.3 (the tree
context), §4 (`:host` in compounds and its reach into the tree); the landing
watch's trial of #1018 (10 December 2026), whose generator is in the watch's
comment on that pull request.
