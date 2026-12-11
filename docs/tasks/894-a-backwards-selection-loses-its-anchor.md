# A backwards selection loses its anchor

**A backwards selection loses its anchor** since Phase 894 ([phase](docs/phases/894-a-selection-its-anchor-and-its-focus.md), [finding](docs/findings/894-what-a-selection-keeps.md)): Phase 894's selection differential found it in 171 answers of 4,239, and it is the defect that a selection has and a `Range` cannot. Nothing was fixed in that phase.

`setBaseAndExtent(btwo@2, aone@1)` — a base that comes after its extent — is a **backwards** selection: DOM §5.6.1 makes the anchor the base and the focus the extent, so both references read `anchorNode` `btwo` at offset 2 and `focusNode` `aone` at offset 1. This engine reads `anchor aone@1, focus btwo@2` — document order, not selection order. The range underneath is the same in all three (`start aone@1`, `end btwo@2`), which is why `toString()`, `getRangeAt`, `containsNode` and `deleteFromDocument` all agree: the engine stores the selection as a range and derives the anchor and focus from it, which is right exactly when the selection was made forwards.

A backwards selection is not an error and not a corner: shift-click, `extend` (once it exists), `setBaseAndExtent`, and every drag to the left make one. What it breaks is anything that reads the direction — a page restoring a selection, a toolbar that asks which end is the caret, an editor that extends the right side.

**Phase 911** ([phase](docs/phases/911-backwards-selection.md),
[finding](docs/findings/911-selection-direction.md)) preserves the base and
extent, including when the ordered range tracks DOM changes. It removes all 171
backward-selection disagreements in the original lane (632 to 461). It exposes
`direction`, matching Chromium on the initial forwards, backwards and collapsed
cases; jsdom does not expose that property.

**Phase 1044** ([phase](docs/phases/1044-a-script-leaves-the-selection-direction-chromium-has.md),
[finding](docs/findings/1044-a-script-leaves-the-selection-direction-chromium-has.md))
measured the rest against Chromium 158 and fixed it: a script's edit of the
held Range — `setStart`, `setEnd`, `selectNode`, and the rest, `insertNode`
excepted — leaves the selection the way Chromium leaves it (forwards, or a
directionless caret), where this implementation used to preserve the draft's
direction; `collapseToStart`/`collapseToEnd` now hand back a new Range as both
references report; a boundary outside the document's tree is ignored after its
offset has been checked, a shadow tree counting as in it; and a cross-tree pair
can no longer be held as one range — `setBaseAndExtent` collapses onto the
later end in composed order keeping the raw comparison as the direction,
`extend` onto the new focus. Suite 911's two jsdom-pinned lines flipped to
Chromium's answers; suite 1044 pins all four groups. The `extend()` task is
separate and was done in phase 948.

## Files

`src/js/DomTraversalBindings.cpp` (the `Selection` object and live `Range`)

## Described in

Selection API §2 (anchor, focus and direction), §3 (`setBaseAndExtent`, `getRangeAt`, and `direction`), `docs/findings/894-what-a-selection-keeps.md` (cause 2)

## Note

The range the selection returns and the answers about the selected text are right today, so a fix that keeps the range and adds the direction to the selection is the smaller change than replacing the model — and it is the one the two references' behaviour describes.
