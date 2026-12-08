# `transition` sets four longhands where both references set five

**`transition` sets four longhands where both references set five** since Phase 962
([phase](docs/phases/962-a-vendor-prefixed-property-is-routed-and-checked.md),
[finding](docs/findings/962-what-a-vendor-prefix-names.md)): the alias-table measurement for
`docs/tasks/814-a-vendor-prefix-gets-past-the-guard.md` ran `transition` values against the
references, and both of them set a fifth longhand this engine does not have.

`setProperty('transition', 'all 1s')` sets `transition-property`, `transition-duration`,
`transition-timing-function` and `transition-delay` here (`length` 4). jsdom 31.0.0 and
Chromium 158.0 both answer `length` 5: `transition: all 1s` also sets `transition-behavior`
to `normal`, and `setProperty('transition', 'all 1s allow-discrete')` — which both references
take, `cssText` `transition: 1s allow-discrete;` and `transition-behavior` reading
`allow-discrete` — is refused here outright. `animation`'s family is not part of this row
(`animation-behavior` does not exist yet in either reference's shorthand).

**Still open:** add the `transition-behavior` longhand to the transition shorthand's expansion,
its reset value `normal`, and the `allow-discrete` (and `allow-discrete normal`) keyword the
shorthand takes in CSS Transitions 2.

## Files

`src/js/DomStyleBindings.cpp` (the `transition` shorthand and its longhands),
`src/css/StyleResolver.cpp` (the computed side)

## Described in

CSS Transitions 1 §2.1 (`transition-behavior` is the fifth longhand), CSS Transitions 2
(`allow-discrete`), `docs/phases/962-a-vendor-prefixed-property-is-routed-and-checked.md`

## Note

Measure `d.style.setProperty('transition', 'all 1s')` and `d.style.length` against jsdom 31.0.0
and Chromium 158.0 — both say 5 — then `getPropertyValue('transition-behavior')` (`normal`,
and `allow-discrete` after `transition: all 1s allow-discrete`). Suite
`tests/suites/962-a-vendor-prefixed-property-is-routed-and-checked.cpp` excludes the
transition `length` and names this row.
