# Finding 1303 — The gradient path left background tile properties unread

`background_tile_geometry` already resolved a layer's size, position and repeat
for URL images, but gradients bypassed it and filled one rectangle over their
clip. As a result, gradient halves of WPT `space`/`round` comparisons could not
show the requested tile. Simply enabling the geometry for every gradient was
not safe: root-background reference pages use a gradient clipped to the whole
viewport, while the default gradient path also has whole-clip behavior. Tiling
those cases changed pairs that had agreed.

Phase 1303 enables shared geometry only when the layer has non-default size,
position or repeat, keeps a full-viewport clip on the legacy whole-rectangle
path, and extends repeated tile walks back to the clip's leading edge. Six
`background-repeat-space-*` pairs now agree. The gradient half of
`background-repeat-space-1b`, `-2` and `-3` still needs investigation; their
pairs remain in the ledger. This is partial progress on task 714, not a claim
that its remaining 129 disagreements have been resolved.
