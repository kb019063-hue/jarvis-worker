# Finding 857 — the list and the attribute are decoupled

Phase 857 (a sheet's `media` list) measured three things worth keeping.

## 1. The sheet's MediaList is not a reflection of the element's attribute

The natural implementation — a `MediaList` that reads and writes the owning
`<style media="…">` element's attribute — is wrong on both ends, and the
references say so:

```
<style media="print">p{color:red}</style>
sheet.media.mediaText = 'screen'
  jsdom 31 / Chromium 158:  sheet.media.mediaText == 'screen'
                            getComputedStyle(p).color  == rgb(255, 0, 0)  (the sheet applies)
                            style.getAttribute('media') == 'print'        (untouched)
```

The list is **set from** the attribute once, at the sheet's creation (CSSOM
§6.4.1), and from then on it is the list's own state: writes go to the list,
the cascade reads the list, and the attribute stays exactly as the page wrote
it. A `mediaText` write re-evaluates the cascade without the element ever
changing — which is why the probe asks the computed colour and the attribute
in the same breath. The engine stores the text on the `ParsedSheet`
(`media_text`), not on the element, for exactly this reason. Whether a *later*
change to the element's attribute feeds forward into the list was not asked of
the references, so nothing here claims it either way.

The constructed sheet's default surprised too: `new CSSStyleSheet().media.mediaText`
is `''` in both references — not the `'screen'` an older draft of
`CSSStyleSheetInit` suggests.

## 2. Three crude print filters were three opinions of one question

The applied decision lived in three places — `sheet_is_applied`, the element
filter in `style_elements_of`, and the `<style>`-only walk in
`document_style_sheets` — and all three answered it with
`ascii_lower(attr).find("print") == npos`. Three opinions, subtly different:
two dropped the element from the object model entirely (so
`document.styleSheets[0]` was `undefined` on a `media="print"` page), and one
let the sheet exist but never apply. The standard's shape is: the sheet always
exists, and one media-query evaluator decides whether the cascade reads it.
`evaluate_media_query` now lives in `DomBindings.{hpp,cpp}` where `matchMedia`,
`@media` rules and the sheet's list all reach it, and the cascade's skip is a
question about the sheet's `media_text`, not the element's attribute.

## 3. The instrument's conventions bite in small ways

Two probes failed before they measured anything, both worth remembering: the
Chromium driver strips the line `function OUT(s) { console.log(s); }` from the
program by an anchored regex, so a program that starts with a newline fails
with "Identifier 'OUT' has already been declared" instead of answering; and
answer lines are the text `KEY | hits=…` — a probe that prints `KEY | value`
runs and prints and is parsed into nothing. And one WebIDL detail the suite
pins: `media.item(0)` past the end is `null` while `media[0]` is `undefined` —
the method's `DOMString?` return and the indexed getter's missing-index rule
are different sentences of the same spec.
