# The rest of the host cascade

What the landing watch's page of 10 December 2026 still finds around Phase
1018's mend ([task 923](923-getcomputedstyle-does-not-apply-a-host-rule-to-the-host.md),
struck by [#1018](https://github.com/kb019063-hue/jarvis-worker/pull/1018)):
1,760 hosts made by script, each with one rule in its tree's sheet, asked of
Chromium 158 — of the 7,779 answers the page takes, main differs on 2,215 and
#1018 leaves 1,188. Phase 1018 took 1,027 of them (the `:host` rule that
names the host) and lost none; the rest stand on `main` as they stand with
#1018, and each is its own piece:

- a child in the shadow tree does not inherit from its host in
  `getComputedStyle` — every `inner` line of an inherited property (the tree's
  `<b class=inner>` inside `<x-a>` reads the body's colour where the browser
  reads the host's);
- `:host .inner` and `:host > .inner` do not reach the child: a `:host`-rooted
  compound matches nothing in the computed cascade, where in the browser the
  rest of the compound is matched against the child from the host;
- `:host-context(…)` does not match the host (it needs the nearest shadow-host
  ancestor); `:host:has(.inner)` and `:host:has(*)` style the host in the browser
  and not here — a `:has()` beside a `:host` is a question about the tree this
  engine's host judgment does not ask, uncounted by the watch (as on `main`) and
  left with the rest of the † set;
- `matches()` and `querySelector` throw `SyntaxError` where the browser
  answers: `el.matches(':host')` on the host is `false` from the document and
  `:not(:host)` matches the elements that are not hosts, inside a tree and
  out;
- a default namespace in the tree's sheet (`@namespace url(…svg); :host(x-a)`)
  leaves the host styled here where the browser leaves it alone: the engine has
  no `@namespace` support at all, so the type in `:host()` is never qualified —
  a stylesheet feature of its own, not a host one;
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
