# A selection has no `extend()`

**A selection has no `extend()`** since Phase 894 ([phase](docs/phases/894-a-selection-its-anchor-and-its-focus.md), [finding](docs/findings/894-what-a-selection-keeps.md)): Phase 894 built the selection differential — 200 pages, 4,239 answers, graded only where jsdom 31.0.0 and Chromium 158.0.0 agree — and found 632 answers this engine gives that both references refuse, in two causes. This is the larger one, 461 answers. Nothing is fixed yet.

`Selection.extend(node, offset)` moves the selection's **focus** to a point and leaves its **anchor** where it was (DOM §5.6.6), which is what makes shift-click and a keyboard extension work without rebuilding the selection. Both references have it; this engine's `window.getSelection()` object has no `extend` at all — `typeof s.extend` is `undefined`, and it is the one `undefined` in a list of the interface's thirteen methods. The consequences are answers of their own: `s.extend(text, 2)` throws `TypeError` instead of moving the focus to `text@2`, and `s.extend(text, 99)` — an offset past the end — throws `TypeError` where both references throw `IndexSizeError`.

That last one is why the row is worth its own line rather than a note: a page that catches `IndexSizeError` and clamps the offset cannot tell it from `TypeError`, which means "there is no such method", so the documented fallback path is unreachable here.

**Still open:** `extend` itself — the method, its argument validation (an offset past the node's end is `IndexSizeError`, as `collapse`'s already is), and its behaviour on a selection with no ranges (`TypeError`, because there is nothing to extend). Whether it shares its implementation with `setBaseAndExtent` is the second half: the two differ only in which end they keep, and `setBaseAndExtent` is here and correct.

## Files

`src/js/DomWindowBindings.cpp` (the `Selection` object), `src/js/DomDocumentBindings.cpp`

## Described in

DOM §5.6 (`Selection`), §5.6.6 (`extend`), §5.6.4 (`setBaseAndExtent`, the method it mirrors), `docs/findings/894-what-a-selection-keeps.md` (cause 1)

## Note

`empty()`, `deleteFromDocument`, `containsNode`, `collapseToStart`/`collapseToEnd` and the range list all agree today, so the interface is complete but for these two methods and the direction; the fix is a method, not a model.
