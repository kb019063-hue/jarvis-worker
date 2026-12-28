# Phase 789 — logical insets also compute to their physical partners

[Phase 781](781-three-computed-values-the-differential-can-ask.md) made the
logical inset longhands readable in the CSSOM and left one paired-value question
open: on the same `horizontal-tb` element, both references returned the logical
value and its mapped physical value, while Litebird returned the logical value
beside `auto` for the physical side. This phase closes that computed-style gap
for `horizontal-tb` insets; it does not change layout or address vertical inset
mapping.

## The mapping, without replacing the logical value

For a horizontal-tb box, block-start/end map to `top`/`bottom`. Inline-start/end
map to `left`/`right` for `direction:ltr`, and `right`/`left` for `direction:rtl`.
The CSSOM's logical longhand still resolves through its own declaration. When a
physical side has no declaration of its own, `computed_longhand` now checks the
computed writing mode, uses the element's computed direction for the inline axis,
and resolves the corresponding logical longhand as that side's physical value.
The physical `inset` shorthand is assembled from those same four physical
longhands, so it reflects the mapping too. A direct-only physical inset continues
to take the existing physical-property path.

The original Phase 781 measurement was:

```
#p { writing-mode: horizontal-tb; direction: ltr;
     inset-block-start: 7px; inset-inline-start: 3px }
                     jsdom 31 / Chromium 158       Litebird before Phase 789
inset-block-start    7px                           7px
inset-inline-start   3px                           3px
top                  7px                           auto
left                 3px                           auto
```

The expanded regression uses both block sides and both inline sides in `ltr` and
`rtl`, checks every mapped physical longhand and `inset`, and verifies that all
four logical longhands retain their computed values. It includes a direct-only
physical-side control. These are CSSOM computed values; no layout is needed.

## How it was verified

The expected values in
[`tests/suites/789-logical-insets-compute-their-physical-partners.cpp`](../../tests/suites/789-logical-insets-compute-their-physical-partners.cpp)
were measured in jsdom 31.0.0 and Chromium 158.0.8127.0. Both references return
`top:7px`, `bottom:11px`, `left:3px`, `right:5px` for the LTR case, and swap the
inline physical sides for RTL while preserving all logical values. They also
return `inset:7px 5px 11px 3px` in LTR and `inset:7px 3px 11px 5px` in RTL.

The focused, repeatable suite command is:

```
$ make -j2 suite SUITE=tests/suites/789-logical-insets-compute-their-physical-partners.cpp
one_suite: 1 suite(s) passed, each alone: horizontal_logical_insets_are_also_their_physical_computed_values
```

The existing logical-value suite also passes unchanged:

```
$ make -j2 suite SUITE=tests/suites/781-three-values-the-differential-could-not-ask.cpp
one_suite: 1 suite(s) passed, each alone: the_three_computed_values_the_selector_differential_could_not_ask
```

The full plain unit run passed all 796 suites and the 114 cross-origin checks.
The new suite passed on the sanitizer build as well:

```
$ make -j2 asan-suite SUITE=tests/suites/789-logical-insets-compute-their-physical-partners.cpp
one_suite: 1 suite(s) passed, each alone: horizontal_logical_insets_are_also_their_physical_computed_values
```

## What remains outside this phase

Phase 789 did not measure or implement vertical inset mapping, and makes no claim
about those CSSOM values. Phase 809 separately measures and maps computed margin
and padding partners in horizontal, vertical and sideways writing modes; it does
not change inset mapping or layout. The initial finding also did not ask about the
cascade order between a logical inset and a simultaneously authored physical
inset; this phase addresses the measured logical-only case and keeps the existing
direct-only physical path intact. Layout positioning and used inset values are
unchanged.
