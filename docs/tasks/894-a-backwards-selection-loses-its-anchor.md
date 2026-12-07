# A backwards selection loses its anchor

**A backwards selection loses its anchor** since Phase 894 ([phase](docs/phases/894-a-selection-its-anchor-and-its-focus.md), [finding](docs/findings/894-what-a-selection-keeps.md)): Phase 894's selection differential found it in 171 answers of 4,239, and it is the defect that a selection has and a `Range` cannot. Nothing is fixed yet.

`setBaseAndExtent(btwo@2, aone@1)` — a base that comes after its extent — is a **backwards** selection: DOM §5.6.1 makes the anchor the base and the focus the extent, so both references read `anchorNode` `btwo` at offset 2 and `focusNode` `aone` at offset 1. This engine reads `anchor aone@1, focus btwo@2` — document order, not selection order. The range underneath is the same in all three (`start aone@1`, `end btwo@2`), which is why `toString()`, `getRangeAt`, `containsNode` and `deleteFromDocument` all agree: the engine stores the selection as a range and derives the anchor and focus from it, which is right exactly when the selection was made forwards.

A backwards selection is not an error and not a corner: shift-click, `extend` (once it exists), `setBaseAndExtent`, and every drag to the left make one. What it breaks is anything that reads the direction — a page restoring a selection, a toolbar that asks which end is the caret, an editor that extends the right side.

**Still open:** the selection's own state — an anchor and a focus rather than a range's two ends — and with it the answers that depend on the order: `anchorNode`/`anchorOffset`/`focusNode`/`focusOffset` after any backwards set, `getRangeAt(0)` (which must stay in document order even when the selection is backwards), and `direction`, which is the property both references derive from it and jsdom does not have. The lane's exclusion of `direction` is a note on the references, not a reason to keep the state wrong.

## Files

`src/js/DomWindowBindings.cpp` (the `Selection` object), `src/js/DomDomBindings` neighbours that create ranges for it

## Described in

DOM §5.6.1 (the anchor and the focus), §5.6.4 (`setBaseAndExtent`), §5.6.3 (`getRangeAt`), CSSOM View §7 (`direction`, the property both references derive), `docs/findings/894-what-a-selection-keeps.md` (cause 2)

## Note

The range the selection returns and the answers about the selected text are right today, so a fix that keeps the range and adds the direction to the selection is the smaller change than replacing the model — and it is the one the two references' behaviour describes.
