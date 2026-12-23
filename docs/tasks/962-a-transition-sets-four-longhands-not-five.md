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

Phase 970 adds `transition-behavior`, its initial value and the fifth
longhand of a single-layer shorthand, including `normal`, `allow-discrete` and
CSS-wide keywords. It measures 12 healed declaration-list answers and a
separate browser matrix with no lost answers. See
[phase 970](../phases/970-transition-behavior.md).

Phase 1065 closes the four parts this row still named
([phase](../phases/1065-a-transition-shorthand-is-a-list-of-layers.md),
[finding](../findings/1065-the-transition-read-was-the-text-that-was-written.md)).
A `transition` is now a list of layers: `transition: width 1s, color 2s` sets
`transition-property` to `width, color` and the other four to one slot each,
and a layer may write all five of its parts
(`all 3s ease-in 1s allow-discrete`). The five longhands recompose into the
shorthand, so a `transition` written before its longhands reads the longhands'
values and not the text that was written; the layer count is
`transition-property`'s and a shorter list is read cyclically against it. The
two longhands whose computed text is not the text written are normalized —
a time in seconds (`1500ms` is `1.5s`, and `calc(1s + 500ms)` is `1.5s`) and
an easing function in its canonical form (`step-start` is
`steps(1, start)`) — while the specified value keeps what was written. The
grammar is CSS Transitions 1 §2 throughout, including `none` being refused
beside another property while `animation-name: none, spin` is still a value.
Measured on three pages against Chromium 158 and jsdom 31.0.0, 1,549 graded
answer lines, nothing lost.

**Still open:** `var()` resolution is a separate engine-wide task, and this
row covers CSSOM and computed values only — it does not implement
discrete-property animation. `StyleResolver`'s own expansion of a
page-declared `transition` still reads one layer into its four fields; nothing
on the three pages reached it, because the computed answers come from
`DomStyleBindings`, so it is named here rather than claimed. Where the two
references disagree nothing is claimed: `transition: none, width 1s` is
refused by Chromium and taken by jsdom, and `linear(0, 1)` computes to
`linear(0 0%, 1 100%)` in one and stays as written in the other.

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

From the row of `AGENTS.md`, moved into this file by the landing session on 18 December 2026: Phase 1065: a `transition` of many layers, the five longhands recomposed into the shorthand, computed times in seconds and easings canonical, the grammar per CSS Transitions 1 §2; 1,549 graded browser answers, nothing lost
