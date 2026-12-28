# Resolved logical insets need the physical used sides

**Finding 1099.** Phase 994 answered resolved physical inset lengths for
out-of-flow boxes, but the four equivalent logical names retained their
computed values, often `auto`. Phase 1099 maps the physical sides back through
the element's own writing mode and direction and serializes the logical
shorthands from them, only where Phase 994's layout guard accepts the box.
Existing physical inset errors are not fixed by this mapping.

Against Chromium 158 and baseline `5da8354`, a 5,281-answer page reports 772
mended and none lost; a 12,481-answer boundary and neighbour page reports 780
mended and none lost. The phase names the generators and test command.

Phase: `docs/phases/1099-resolved-logical-insets.md`.
Task: `docs/tasks/935-an-absolutely-positioned-box-in-a-vertical-rl-block-starts-at-the-left.md`.
