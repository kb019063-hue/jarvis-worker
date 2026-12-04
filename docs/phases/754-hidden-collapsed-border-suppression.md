# Phase 754 — Hidden borders suppress collapsed-edge conflicts

**Finding:** [`docs/findings/754-hidden-collapsed-border-suppression.md`](../findings/754-hidden-collapsed-border-suppression.md)

CSS 2.1 §17.6.2.1 gives `hidden` precedence over every other border at a collapsed edge, regardless of width. The measured case put `border-bottom: 2px hidden` on a row and `border-bottom: 6px solid red` on its cell. Before the fix, the edge painted red.

Two stages prevented the intended suppression. `StyleResolver::expand_shorthand()` recognized `none` and `hidden` but skipped emitting their style longhand; with an explicit width, the fallback that emitted `none` did not run, so the row's computed bottom style was `none`. Even once a hidden candidate reaches the resolver, `candidate_wins()` previously compared width before style, allowing a wider visible border to beat it.

## What changed

- Border-side and `border` shorthands now emit the `none` or `hidden` style longhand when parsing that token. The no-width fallback still supplies a zero width, but no longer overwrites the parsed style with `none`.
- The collapsed-border candidate comparator handles `hidden` before width, style, or origin: hidden beats any non-hidden candidate, and a non-hidden candidate cannot displace hidden. The existing comparisons resolve candidates of the same hidden/non-hidden class.
- `tests/suites/754-hidden-collapsed-table-border-precedence.cpp` checks the shorthand-computed row style and width, confirms the hidden winner propagates to both cells on a shared horizontal row/cell edge and a vertical cell/cell edge, and checks the rendered output is entirely white.
- `collapsed_table_hidden_row_border_suppresses_wider_cell_border` is an exact-pixel reftest: a two-pixel hidden row border suppresses the six-pixel red cell border, leaving the full shared band white.

## Verification

- `make -j2 test`: **767/767** engine suites and **114/114** cross-origin checks pass.
- `make -j2 render-conformance`: **75/77** render reftests match; the other two remain the recorded AVIF-decoder and RTL-inline-paint known failures. Body-origin pages pass **41/41**; canvas toDataURL checks pass **45,016/45,016**.
- `make -j2 suite SUITE=tests/suites/754-hidden-collapsed-table-border-precedence.cpp` and the matching `render_check.py --filter ... --no-self-test --verbose` each pass **1/1**.
- `make -j2 asan-suite SUITE=tests/suites/754-hidden-collapsed-table-border-precedence.cpp`: **1/1** suite passes under ASan/UBSan.

## Scope

The hidden-first rule applies to the cell, row, and row-group candidates already considered on internal shared edges. Table and column origins, outer table edges, and side/direction tie-breakers remain out of scope; this is not a claim of complete CSS collapsed-border conformance.
