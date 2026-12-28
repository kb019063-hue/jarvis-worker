# Comparing the attribute text missed writes

**Finding 966.** Phase 864 kept a copy of the last `media` attribute text in
`SheetEntry` and synchronized the sheet's `media_text` when a later cascade
saw different text. That fixed computed style after a changed attribute, but
not a list read before that cascade. It also cannot distinguish a write of the
same text from no write at all. Thus `sheet.media.mediaText = 'print';
s.setAttribute('media', 'screen')` on `<style media=screen>` left the list as
`print`, even though both jsdom 31 and Chromium 158 answer `screen` immediately.

A second problem follows from the deferred comparison: removing the attribute,
then writing the list before a cascade, caused that cascade to overwrite the
new list with the old pending removal. Both references keep the later list
write. A removal of an attribute that is already absent is not a mutation and
must not reset the list; a foreign-namespace attribute is not the HTML media
attribute. Detached style elements no longer update the sheet a script kept.

The DOM's existing attribute-change hook is reached for `setAttribute`,
reflected setters, `Attr.value`, namespace-aware setters and actual removals,
including same-value writes. Phase 966 uses it to update an existing connected
sheet and invalidate computed styles immediately. It creates no sheet during a
mutation, and list writes still do not write back to the attribute. The
12-case `tools/computed/media_attribute_probe.py` measures the two references
and this engine independently.

Phase: `docs/phases/966-a-sheet-media-list-updates-on-an-attribute-write.md`.
Task: `docs/tasks/868-a-sheets-media-list-follows-the-attribute-at-the-next-cascade.md`.
