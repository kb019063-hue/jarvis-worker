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

**Still open:** the full `direction` semantics: this implementation reports
`none` for a collapsed range, as measured in Chromium, even after a script
collapses a backward Range; the Selection API draft instead preserves direction
when a script mutates its range. jsdom preserves the backward anchor/focus when
a script changes the Range, but Chromium resets it to forwards, so that shape
is not a two-reference agreement. Existing disconnected and shadow-tree handling
and `collapseToStart`/`collapseToEnd` Range replacement are also not addressed.
The missing `extend()` is a separate task.

## Files

`src/js/DomTraversalBindings.cpp` (the `Selection` object and live `Range`)

## Described in

Selection API §2 (anchor, focus and direction), §3 (`setBaseAndExtent`, `getRangeAt`, and `direction`), `docs/findings/894-what-a-selection-keeps.md` (cause 2)

## Note

The range the selection returns and the answers about the selected text are right today, so a fix that keeps the range and adds the direction to the selection is the smaller change than replacing the model — and it is the one the two references' behaviour describes.
