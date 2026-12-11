# Finding 1060: a box among text was placed at its block's corner

An inline-level out-of-flow box among text took the corner of its containing
block for its static position, because the inline pass skipped it and recorded
nothing. `abcd <span style="position:absolute">X</span>efgh` put the span at
(0, 0) where the line had it at 44.08, 0 — the row's own complaint, and the third
of the three defects it named.

The two beside it were already fixed on `main` at `10e357f` (an inline box among
text is painted; an out-of-flow block no longer splits its line), so the row
read as three open defects and was one. Checking before working is the lesson
this finding records: `--dump-paint` and one `getBoundingClientRect()` settled
it in a minute.

The fix is the cursor the line actually reached, float intrusion included. Where
to put it was the work: `sizeof(LayoutBox)` is at 392 of a 400-byte budget that
`tests/suites/423` enforces, and a sixteenth float, a packed pair of 16-bit
halves, and a side pointer were each tried and rejected — the float cost 8
bytes, the packing lost the fraction (Chromium answers `44.08`), and the pointer
was the same 8 bytes as the float. It ends up sharing `inherited_bands_offset_y`,
which is free because the two records are disjoint by construction, with the
cursor stored negated so the sign says which record it is.

Found on the way and **not** fixed: a float's band does not cross a block
boundary here, so the next block's line avoids it in Chromium (`140.94`) and not
in this engine (`40.93`). Float avoidance, not static position; a row of its own.
