# Phase 1729 — a document's `:host` rule styles the host element

A `:host` rule in the document's stylesheet matched the host element in the layout cascade, so
the host was painted with the colour of a rule Chromium never applies, and its `::before` was
generated from one. Finding 1729 has the measurement.

## Change

`src/css/StyleResolver.cpp`: a file-scope helper `has_top_level_host_pseudo` tests whether a
selector's compound carries a `:host` pseudo-class at its top level. The light-DOM candidate
loop of `resolve_style` skips such a selector. The pseudo-element path, `cascade_pseudo_element`,
skips it too, but only for the document sheets: its `take` lambda takes a `document_sheet` flag,
and the shadow tree's sheets (`shadow_scope`) are still read, so a tree's own `:host::before` is
as it was. The shadow-root host block in `resolve_style` is unchanged, and so is the matcher.

`tests/suites/799-generated-content-rules-take-the-specificity-of-their-arguments.cpp`, part 7: its rows
put `:host::before` and `:host(...)::before` in the document sheet and expected one of them to win. Chromium
generates no box for any of them (measured 3 December 2026, both orders), so the rows now expect no box.
Their specificity claim is not checked there any more; the rows had passed only because of the defect.

## Measurement

Chromium 158.0.8127.0 with `getComputedStyle` and the page's own script, and the engine read
through `--dump-paint`, at 800x600:

| the page | Chromium 158 | the engine on `main` | this phase |
| :--- | :--- | :--- | :--- |
| host, no `:host` rule in its tree, document `:host{color:rgb(9,9,9)}` | `rgb(0,0,0)` | `#090909` | `#000000` |
| document `:host::before{content:"B"}` on that host | not generated | painted `#020202` (with the light-DOM skip only) | not painted |
| host, `:host{color:rgb(7,7,7)}` in its tree, document `:host{rgb(9,9,9)}` | `rgb(7,7,7)` | not measured | `#070707` |
| `div:not(:host){color:rgb(3,3,3)}` on a plain `div` | `rgb(3,3,3)` | not measured | `#030303` |

## Gates

On this branch: `make reftests` 129 of 502 pairs disagree, ledger 129, the same set as before;
`make reference-diff` 0 of 321 boxes disagree; `make render-conformance` 45016/45016;
`make diff-trees` 0 of 1500 differ; `check_docs` and `check_suites` pass. The suite
`tests/suites/1729-a-document-host-rule-styles-the-host.cpp` passes.

## Gates (suites)

The ten suites that name `:host` pass with this change: 799 (part 7 corrected, above), 909, 1018, 1053, 1119,
1133, 1144, 1197, 1373, and 1729.

## Not in this phase

The shadow tree's own `:host::before`, which Chromium generates and the engine does not. Row 118's
`getComputedStyle` bullets, which already match.
