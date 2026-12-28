# A sheet's `media` list follows its attribute only at the next cascade, and not when the attribute is written with the value it has

**Done in Phase 966.** A connected stylesheet owner's null-namespace `media`
attribute write now updates its existing sheet's list immediately, even when
the text has not changed; removal updates it too. A removal of an absent
attribute and writes of unrelated or namespaced attributes do not reset the
list. The computed cascade and a previously held list see the same value.
See [Phase 966](../phases/966-a-sheet-media-list-updates-on-an-attribute-write.md)
and [finding 966](../findings/966-comparing-the-attribute-text-missed-writes.md).
The account below describes the old behavior.

Since Phase 864 a `<style>`'s `media` attribute is the live
source of its sheet's `media` list again, and `getComputedStyle` follows it
(the step back of Phase 857 is mended). Two things are left, neither a step
back, measured on 6 December 2026 by the landing session on `main` with
#864 merged, against jsdom 31.0.0, on a page of seven `<style>` elements
and 71 lines (18 differ, 26 on `main` before #864):

| the script does | jsdom | here |
| :--- | :--- | :--- |
| `s.setAttribute('media', 'print')`, then reads `sheet.media.mediaText` | `print` | the old text; `print` once `getComputedStyle` has been asked |
| `s.removeAttribute('media')`, then reads `sheet.media.mediaText` | the empty string | the old text, until the next cascade |
| `sheet.media.mediaText = 'print'`, then `s.setAttribute('media', 'screen')` where the attribute was `screen` already | `screen`, and the sheet applies | `print`, and it does not |
| `sheet.media = 'screen'` on `<style media="print">`, then `s.media = 'print'` | `print`, not applied | `screen`, applied |

The first two: the list is brought up to the attribute where the cascade
collects its sheets and in `sheet_is_applied`, and not where the list itself
is read (`mediaText`, `length`, `item()`, the stringifier). The last two:
the attribute overwrites the list when it differs from the text the list
was last brought up from, and an attribute written with that same text is
no difference; in the references every write of the attribute parses into
the list.

How it was seen:

```
printf '<!doctype html><style id=s media="screen">#e{color:rgb(13,14,15)}</style><div id=e>e</div>' > /tmp/m.html
printf 'const s = document.getElementById("s"), l = document.styleSheets[0].media; s.setAttribute("media", "print"); console.log(l.mediaText); getComputedStyle(document.getElementById("e")).color; console.log(l.mediaText);' > /tmp/m.js
build/litebird --run-script /tmp/m.js /tmp/m.html     # screen, then print; jsdom: print twice
```

## Files

`src/js/DomStyleBindings.cpp` (the sync of `SheetEntry` from the element's
attribute: on every read of the list, and on every write of the attribute
whatever its text), `tools/computed/rules.py` (two questions for the
references: the list read before any computed style, and the attribute
written with the text it has after a list write), the suite of Phase 864.

## Described in

HTML, "The `style` element" (the `media` attribute); CSSOM §6.1 (`MediaList`);
Phase 864 and its finding; the line of 6 December in #864.
