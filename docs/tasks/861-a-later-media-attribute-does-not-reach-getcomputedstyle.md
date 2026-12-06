# A `media` attribute changed after the sheet was made does not reach `getComputedStyle`

**Still open, and a step back from `main` as it was before Phase 857** in
this one answer. Phase 857 (#857, Bittern) gives a sheet its `media` list:
the list is set from the element's attribute when the sheet is made, and the
cascade behind `getComputedStyle` asks the list from then on. A script that
changes the attribute afterwards (`style.media = 'print'`,
`setAttribute('media', …)`, `removeAttribute('media')`) changed what
`getComputedStyle` answered before, as it does in jsdom 31.0.0; now the
list, and that answer, stay as they were. What is painted follows the
attribute before and after. Measured on 6 December 2026 by the landing
session, `main` at `ddf2c69` against `main` with #857 merged, on
`<style id=s media="screen">#e{color:rgb(13,14,15)}</style>` and
`<style id=s2 media="print">#f{color:rgb(1,2,3)}</style>`, after one
`getComputedStyle` had been asked:

| the script then does | `getComputedStyle`, before and in jsdom | with Phase 857 |
| :--- | :--- | :--- |
| `s.setAttribute('media','print')`; `s2.setAttribute('media','screen')` | `#e` `rgb(0, 0, 0)`, `#f` `rgb(1, 2, 3)` | `rgb(13, 14, 15)`, `rgb(0, 0, 0)` |
| the same, then `document.styleSheets[0].media.mediaText` | (no such property before; jsdom `print`) | `screen` |
| `s.removeAttribute('media')` | `#e` `rgb(13, 14, 15)` | the same |
| `s.media = 'print'` on the element | `#e` `rgb(0, 0, 0)` | `rgb(13, 14, 15)` |

The finding of Phase 857 says it: "Whether a later change to the element's
attribute feeds forward into the list was not asked of the references, so
nothing here claims it either way." jsdom answers that it does. Three smaller
things of the same list, none a step back: `sheet.media = 'screen'` does not
forward to `mediaText`, `mediaText = null` writes `null` where jsdom writes
the empty string, and the text is given back as written (`  SCREEN ,  print
and (orientation:landscape) `) where jsdom serialises it.

How it was seen:

```
printf '<!doctype html><style id=s media="screen">#e{color:rgb(13,14,15)}</style><div id=e>e</div>' > /tmp/m.html
printf 'const c = () => getComputedStyle(document.getElementById("e")).color; console.log(c()); document.getElementById("s").setAttribute("media", "print"); console.log(c());' > /tmp/m.js
build/litebird --run-script /tmp/m.js /tmp/m.html    # rgb(13, 14, 15) twice; the second was rgb(0, 0, 0)
```

## Files

`src/js/DomStyleBindings.cpp` and `src/js/DomBindings.cpp` (the sheet's
`media_text` and `evaluate_media_query`: the attribute's change has to reach
the list, as the list's own writes already reach the cascade),
`tools/computed/rules.py` (a question for the references: the attribute
changed after the sheet exists), the suite of Phase 857.

## Described in

HTML, "The `style` element" and "The `link` element" (the `media`
attribute); CSSOM §6 (`MediaList`, `StyleSheet.media`); Phase 857 and its
finding; the line of 6 December in #857.
