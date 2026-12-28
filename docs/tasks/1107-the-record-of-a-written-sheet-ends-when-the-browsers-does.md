# The record of a written sheet ends when the browser's sheet does [-]

**Open.** A `<style>` element's sheet is made again by the browser when the
element's children change (`textContent` written, a node appended, a text
node's data written), when the element leaves a document or enters one, when
its `innerHTML` is written, or when its `type` is written to a value that is
not CSS (the sheet ceases to be). The document's record of the sheet must end
with it: both cascades -- `getComputedStyle` and the layout -- then read the
element's text as `main` does, and the rules a script wrote to the sheet
through the CSSOM object it held are gone from both.

The defect (Lander's return of the 14 December watch, the `tx` page; and of
the 16 December watch): the record the document kept of a written sheet
outlived the sheet itself. After `insertRule` of a 20px rule (or a rule's
`style.width = 30px`), (1) setting the element's `innerHTML` to nothing, or
(2) setting `type = text/plain` and removing and appending the element again,
left the written rule in the cascade: `offsetWidth` answered 0 as the browser
does, but the record kept the written rule where the browser had made a new
empty sheet (or none). Virel's Chromium 158 trial of 22 December found the
disagreement reaches `getComputedStyle` as well: the browser answers `auto`
for `getComputedStyle(probe).width` in both cases, where the record that
outlived the sheet answered the written rule's width.

The CSSOM sheet object a script holds keeps the rules written to it --
`cssRules` reads them -- but the cascades read the element's text once the
sheet is made again or ceases to be. The one write the browser does *not* end
the record on is the element's own `disabled` attribute: it reflects into the
sheet's `disabled`, switching the sheet off and on while the record and its
rules stay.

The cut that keeps the added work off the `getComputedStyle` hot path: the
cascade's `type` check reads the attribute through the pointer, not
`get_attribute` (one map lookup when the sheet has no `type`, the common
case), and `sheet_of` reads a `<style>`'s text again only when the connection
epoch moved or a `textContent` write is pending -- the two ways its text
changes -- instead of on every call. A `<link>`'s text is a loaded resource
whose `href` can change without either, so it is still read on every call.
The branches fire on the same conditions as before; the lifetime behaviour
this task holds is unchanged.

Virel's Chromium 158 trial of 22 December (35 cases, 3 LOST) found the
`disabled` handling wrong: a `<style>` element has no `disabled` content
attribute (HTML §4.2.6). `styleEl.disabled` is a pure IDL getter/setter
delegating to the associated sheet's disabled flag -- `styleEl.disabled =
true` switches the sheet off without leaving an attribute behind, and
`<style disabled>` and `setAttribute("disabled", "")` leave the sheet
applied. A check of `owner->has_attribute("disabled")` in the two cascades
and an attribute-change hook disabled the sheet for the last two, in the
document and in a ShadowRoot alike. The mend: `HTMLStyleElement`'s `disabled`
is no longer a reflected content attribute; it delegates to the sheet's
flag, and the sheet's own disabled flag is the only switch that takes a
sheet out of either cascade. `<link>` keeps its attribute -- a link does
have one.

## Files

`src/js/DomStyleBindings.cpp` (`sheet_of`, the gCS collect loops),
`src/js/DomNodeBindings.cpp` (`set_text_content`),
`src/js/DomObserverBindings.cpp` (the `disabled` attribute hook),
`include/litebird/dom/Element.hpp` (the pending-write flag),
`src/dom/Document.cpp` (`forget_cssom_sheet`),
`include/litebird/css/DocumentStyles.hpp`, `src/css/DocumentStyles.cpp`
(`is_css_type_attr`), `tests/suites/1107-a-page-reads-every-stylesheet-it-has.cpp`

## Described in

HTML, the `style` element (a sheet is made again when its children change);
CSSOM (`CSSStyleSheet` and the rules written through it);
`docs/phases/1230-a-document-reads-all-its-stylesheets.md`

## Note

The task this came from -- "The engine reads at most 256 stylesheets" -- is
done on `main` in Phase 1230. What is open here is the lifetime of the record
of a *written* sheet, which the 256-count fix did not touch.
