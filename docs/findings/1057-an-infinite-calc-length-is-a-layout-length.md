# Finding 1057 — an infinite calc() length is a layout length

Both references echo a `calc()` division by zero as `calc(infinity * 1px)` (and
`NaN`, `-infinity`), but the engine lays out the text it stores. A stored
non-finite length therefore changes the laid-out box: an infinite one becomes an
infinite `offsetWidth` in this engine, and a NaN one changes from 0 to auto. Chromium
clamps an infinite width to about 2^25 px and makes NaN and negative infinity
0 px. The echo can only follow the layout rule for non-finite lengths, which the
engine does not have. Phase 1057 records the measurement and changes no engine
code.
