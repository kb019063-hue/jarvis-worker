# An inherited font did not replace the user-agent control font

The layout style begins as a copy of the parent's inheritable properties, then
applies user-agent and author declarations. An `inherit` longhand that did
nothing no longer had the parent's value after the user-agent sheet had set a
button's font. The `font` shorthand additionally treated `inherit` as if it
were an ordinary shorthand and reset shaping features instead of expanding the
keyword. The separate computed-style reader concealed the difference.

Phase 1193 ([phase](../phases/1193-inherited-font-values.md)) expands the
inherited shorthand and restores each implemented inherited font longhand from
the inheritance parent. The focused regression suite checks the layout's
font and the control's actual rectangle. On a 3,841-reading browser trial,
192 readings are mended; four input heights show an existing 1.4em minimum
also reproduced on main by an explicit-font control. A second 4,141-reading
neighbour trial mends 104 with none lost. A third trial mends 366 and finds
three button-top losses also present on main through equivalent absolute-size
controls. The phase gives the commands and the remaining gaps.
