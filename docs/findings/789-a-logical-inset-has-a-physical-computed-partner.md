# Finding 789 — a logical inset has a physical computed partner

**Severity:** a CSSOM computed-style mismatch. The logical longhand itself had
been fixed in Phase 781, but its mapped physical side still read as the physical
property's initial `auto` rather than the reference value. This needs no layout:
the disagreement is present in `getComputedStyle` before the element is laid out.

**Found by:** the remaining row of
[`docs/tasks/781-a-logical-inset-is-also-its-physical-one.md`](../tasks/781-a-logical-inset-is-also-its-physical-one.md),
measured beside Phase 781's logical-inset assertions. The references for the
original LTR case were jsdom 31.0.0 and Chromium 158.0.8127.0:

```
#p { inset-block-start: 7px; inset-inline-start: 3px }
                     jsdom 31 / Chromium 158       Litebird before Phase 789
inset-block-start    7px                           7px
inset-inline-start   3px                           3px
top                  7px                           auto
left                 3px                           auto
```

The paired values are not alternatives for one CSSOM property. The logical
longhand keeps its computed value and, for `horizontal-tb`, its physical partner
has the same computed value. Block-start/end map to `top`/`bottom`; inline
start/end map according to `direction` (`ltr` start is `left`, `rtl` start is
`right`). The original case was LTR; the Phase 789 suite measures both directions
and both ends in jsdom and Chromium.

## Why it was easy to miss

The computed-style block held the logical and physical properties under separate
names. `computed_longhand` knew how to return the stored logical value, but a
physical query such as `top` found no declaration and fell through to the
physical property's initial value. The selector differential asks one property
per selector, so it could not compare `inset-block-start` and `top` on the same
element.

## Resolution in Phase 789

When a physical inset has no declaration, the computed-value path now checks for
`horizontal-tb` and reads the corresponding logical longhand; it uses computed
`direction` to choose the inline partner. The logical longhand continues through
its own computed-value path, and physical-only declarations keep their existing
physical path. The `inset` shorthand uses the mapped physical longhands. Vertical
writing-mode behavior and conflicts between simultaneously authored logical and
physical insets were not part of this measurement and remain outside this fix.

The reference-backed regression is
[`tests/suites/789-logical-insets-compute-their-physical-partners.cpp`](../../tests/suites/789-logical-insets-compute-their-physical-partners.cpp).
It checks all four logical and physical sides in LTR and RTL, both `inset`
shorthand serializations, and a direct-only physical-value control. Run it with:

```
$ make -j2 suite SUITE=tests/suites/789-logical-insets-compute-their-physical-partners.cpp
one_suite: 1 suite(s) passed, each alone: horizontal_logical_insets_are_also_their_physical_computed_values
```

No vertical writing-mode result is claimed: the engine does not support it and
neither reference was measured there.
