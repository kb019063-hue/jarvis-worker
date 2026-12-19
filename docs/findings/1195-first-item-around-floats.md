# Finding 1195: A float band did not displace the first inline item

The inline layout pass asked whether an item fit beside floats only if the
line already contained a fragment. The first item therefore overran an
occupied band instead of moving down to a wider one. Merely changing that
condition is insufficient: placement independently re-computed y from line
heights, losing any skipped space, and a word can be split across adjacent
inline elements without a break opportunity.

Phase 1195 finds successive float-band bottoms, preserves line starts through
placement and considers adjacent unbroken text fragments together. It keeps
first-line indentation when leading siblings are floats. Its independent
Chromium measurements and remaining Unicode/intra-word breaking limitations
are recorded in the phase.
