# A `media` attribute changed after the sheet was made does not reach `getComputedStyle`

**Done in Phase 864** ([phase](docs/phases/864-a-later-media-attribute-reaches-the-cascade-and-its-list.md),
[finding](docs/findings/864-the-attribute-is-the-lists-live-source.md)), measured first: the
attribute is the list's live source — a `setAttribute`, the reflected
`style.media` write or a `removeAttribute` overwrites the sheet's `media_text`
(even after a `mediaText` write, and a removal makes it `''`, matching all) and
the cascade follows it; `getComputedStyle` answers as `main` did before Phase
857 and as jsdom 31.0.0 answers, with `mediaText` reading the attribute's new
text. The measurement also answered the direction Phase 857 had left
unprobed, and three of the smaller gaps from #857's landing read: a media
query list matches when **any** of its alternatives matches (`screen, print`
applies on this engine's screen; the engine had refused both alternatives
here); `mediaText = null` writes the empty string (`undefined` still writes
the string `"undefined"`, as WebIDL's non-nullable `DOMString` has it); the
list serialises on read — trimmed, lowercased, runs of whitespace collapsed,
the feature's colon `feature: value`, alternatives joined with `, ` — and
`appendMedium`/`deleteMedium` work on the serialised items; and
`sheet.media = …` is put forwards to `mediaText` (CSSOM's
`[PutForwards=mediaText]`), which a `@media` rule's `media` is not — that
assignment is a plain expando in both references, and is left as they leave
it. The rule-list corpus asks the attribute's change (`attr-change-print`,
`attr-remove`), grading 7,718 answers with the ledger exact at 908 — the
attribute questions were never debts, because they agree since this phase;
README's row and the ci.yml comment carry the numbers. `tests/suites/864-a-later-media-attribute-reaches-the-cascade-and-its-list.cpp`
pins all of it.

**The original, as it was before Phase 864** in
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
