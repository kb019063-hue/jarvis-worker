# Finding 644: Collapsed row borders were painted independently of cell winners

The previous collapsed-border resolver gathered only cell candidates. For a shared horizontal edge, it propagated the cell winner to both adjacent cells, but left the adjacent row border on its row box. That row border could therefore paint a second band even when a same-width/style cell border should win.

The resolver now includes the adjacent row's bottom/top border as a lower-origin candidate, compares width then style then origin, passes the winner to the cells, and suppresses those row edges on the shared boundary. Pixel tests check both the cell-over-row equal tie and row-over-cell width win, along with the exact band end. The regression suite separately inspects the resolved paint overrides and checks rendered pixels.

Verification on the measured tree: focused render reftests report **3/3** matching; the new engine suite reports **1/1** passing. The former Phase 619 known failure now passes and was removed from the known-failure list.

Still open: this is a scoped horizontal row/cell fix, not full CSS collapsed-border resolution. Row groups, columns, column groups, table-origin candidates, outer edges, hidden suppression, and direction/side ties need independent measurements and follow-up.
