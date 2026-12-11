# An invalid `background` declaration the cascade keeps is echoed by the computed value, where both references drop it

Found by Phase 1059's probes
([phase](../phases/1059-a-layered-background-and-a-border-image-read-back.md)),
outside that phase's two defects and not fixed there.

A `background` whose layers put the colour anywhere but the final layer is a
parse error (CSS Backgrounds 3 §3.1: `<bg-color>` is part of `<final-bg-layer>`
alone). `background: red, url(x.png)` on a `style` attribute reads back —
declared and computed — as follows, measured on 11 December 2026 against
jsdom 31.0.0 and Chromium 158.0.0 on a page whose base is
`http://example.test/dir/`:

| what is asked | here | jsdom 31.0.0 | Chromium 158.0 |
| :--- | :--- | :--- | :--- |
| declared `background` | `""` | `""` | `""` |
| computed `background` | `red, url(x.png)` | `rgba(0, 0, 0, 0)` | `rgba(0, 0, 0, 0) none repeat scroll 0% 0% / auto padding-box border-box` |

The declared side drops the declaration as both references drop it (Phase
1059's layer grammar refuses it). The computed value still holds the text the
cascade's `background` expansion keeps under the shorthand's name, and reads
it back — the stale-text fallback of the computed `background`
(`computed_value`, "A declaration the expander cannot interpret is not
rewritten as a guessed layer; retain the old fallback"). Both references
answer the box's untouched value: the declaration is dead and no fallback
text of it should be read. The two references split on the untouched value's
text (Chromium composes the full initial layer string, jsdom writes the
colour), so what is graded is the verdict — no echo of the dead text — and
the form the engine already gives an untouched box.

The same fallback answers a layered shorthand whose layers are gradients or
whose positions are the keyword form; those the composers of both the
one-layer and the layered form leave to "their own normalization" — the gap
[task 910](910-a-background-read-after-a-later-colour-shows-the-colour-alone.md)
holds — and are not this row.

**Still open:** all of it.

## Files

`src/js/DomStyleBindings.cpp` (`computed_value`'s `ShorthandKind::Background`
branch: the fallback for a declaration the expander cannot interpret)

## Described in

CSS Backgrounds 3 §3.1 (`<final-bg-layer>`), CSS Cascade (a declaration that
does not parse is not added),
`docs/phases/1059-a-layered-background-and-a-border-image-read-back.md`

## Note

`document.getElementById('x').setAttribute('style', 'background: red,
url(x.png)')` then `getComputedStyle(x).background` is the smallest probe:
both references answer the untouched value, this engine echoes the text.
