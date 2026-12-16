# Finding 1143: CSSOM and layout used different sheets (draft)

The script-facing CSSOM and layout resolver read different models. CSSOM
writes call `touch_sheet` in `src/js/DomStyleBindings.cpp`, advancing a style
generation used by computed style. An element-owned sheet did not give its
changed rules to `DocumentStyles::build_resolver`, which reads the element's
original text. `Document::ensure_layout` checked the DOM tree version, which a
CSSOM edit does not change. A geometry read could consequently describe the
old sheet while `color` and `display` described the new one.

Element-owned CSSOM writes now update a document-owned record and invalidate
layout. The record serializes the rules lazily on the next reflow, once for a
batch of writes, using no live JS realm. Layout reparses them in their original
cascade position without rewriting DOM text. The record is discarded when a style owner disconnects or
its source changes. A retained detached sheet does not affect a replacement.
An explicit source-generation marker distinguishes a change and restoration
of the original source from an unchanged sheet. The rule's owning realm is
used when an iframe's declaration setter is called from a different realm.

A constructed sheet already had a shared adoption record, but the layout did
not compare its generation, and the record did not reflect disabled or media.
The document records adopted generations on layout and reflows on a change;
the serialized record includes enabled and media state.

Verification and seven independent Chromium comparisons are in Phase 1143:
189 readings, 66 mended, 0 lost on main `97d3ec46`. Unit, conformance, WPT
and differential results are recorded there as well. Linked-sheet CSSOM and
imported-sheet object loading remain outside this finding's scope.

**Blocking regression:** Correctly replacing the sheet object exposes the
realm-wide CSSOM object caches, which keep the old sheets rooted after their
source is replaced. Phase 1143 gives a reproducible 50,000-replacement memory
measurement. This draft is not ready to land.
