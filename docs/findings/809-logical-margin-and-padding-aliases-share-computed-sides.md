# Finding 809 — logical margins and padding share computed sides

Status: **resolved**. The Phase 806 computed-style lane found margin and
padding logical longhands whose mapped physical partners were left at their
`0px` initial values. The first implementation added the partner lookup for
`horizontal-tb`, but had not measured vertical writing modes or reconciled a
simultaneously declared physical and logical spelling.

Phase 809 measured the five modern writing modes in both references. Both
references return the same value through either spelling, in both mapping
directions, with inline sides also following `direction`. They select one
cascade winner for both spellings: source order at equal priority, with
specificity and `!important` retaining their usual precedence. The engine now
uses the same mapping and winner for CSSOM computed values.

The follow-up probe also exposed a separate failure to expand
`margin-block`, `margin-inline`, `padding-block` and `padding-inline`. Phase
809 now expands each one- or two-value shorthand to its logical start/end
longhands before computed-value mapping. The computed logical shorthand is
assembled from those values, and the physical `margin` and `padding` values
reflect their mapped sides. Both references agree on the shorthand values and
partners. The fix is CSSOM-only; no layout behavior is changed.

The historical Phase 806 lane remains open for its other seven original
causes. Its current ledger records 83 disagreements, down from 193 in the
first run; Phase 809's longhand correction reduced the count to 95, and
independent computed-keyword fixes in Phase 818 reduced it further. The
focused suites and measurements are recorded in
[Phase 809](../phases/809-logical-margins-and-padding-map-to-physical-computed-sides.md).

## Evidence

- jsdom 31.0.0 and Chromium 158.0.8127.0 agree on logical-only and
  physical-only margin/padding declarations in `horizontal-tb`,
  `vertical-rl`, `vertical-lr`, `sideways-rl` and `sideways-lr`, each with
  `ltr` and `rtl`.
- Both references map the four logical-axis shorthands to their logical
  longhands and physical partners. In horizontal LTR, for example,
  `margin-block: 5px 6px` yields `margin: 5px 0px 6px`, while
  `margin-inline: 7px 8px` yields `margin: 0px 8px 0px 7px`. One shorthand
  value supplies both sides; two values supply start then end.
- Both references make source-order, specificity and importance probes return
  one winner for both the physical and logical property names. Physical
  `margin`/`padding` shorthands also conflict with corresponding logical
  declarations by normal cascade order.
- Chromium maps the accepted legacy `lr`, `lr-tb`, `rl`, `rl-tb`, `tb` and
  `tb-rl` writing-mode values to the measured modern side mappings. jsdom
  refuses those legacy computed-style probes with a TypeError; they are not
  represented as a two-reference agreement.
