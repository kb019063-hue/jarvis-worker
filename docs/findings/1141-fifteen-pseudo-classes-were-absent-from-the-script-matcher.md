# 1141. Fifteen pseudo-classes were absent from the script matcher and fell through in `StyleResolver`

## What was wrong

Reproducing Row 170 (`docs/tasks/1140-fifteen-pseudo-classes-the-script-matcher-does-not-know.md`)
against Chromium 158 exposed three coupled gaps across selector parsing,
media-element state, and the layout cascade:

1. **`SelectorParser::read_pseudo` lacked fifteen non-functional pseudo-classes
   supported by Chromium 158**:
   `:open`, `:playing`, `:paused`, `:muted`, `:seeking`, `:stalled`,
   `:buffering`, `:volume-locked`, `:picture-in-picture`, `:future`, `:past`,
   `:current`, `:active-view-transition`, `:-webkit-autofill`, and
   `:-webkit-any-link` were absent from `simple[]` in `src/dom/Selector.cpp`.
   Every `querySelector` / `matches` / `closest` call naming one threw
   `SyntaxError`, and once Phase 1119 routed unknown stylesheet pseudo-classes
   through `SelectorList::parse`, rules such as `div:not(:open) { width: 7px }`
   were dropped from stylesheets as well (the 30 lost lines of `#1119`'s `cs`
   trial page). In addition, `Pseudo::Link` only checked HTML `<a>` and
   `<area>` elements, missing SVG `<a>` elements carrying `href` or
   `xlink:href` where Chromium 158 matches `:link`, `:any-link`, and
   `:-webkit-any-link`.
2. **`HTMLMediaElement`'s live `paused` and `muted` states lived only as hidden
   slots on JS wrappers**:
   `src/js/DomHtmlBindings.cpp` kept `mediaPaused` and `mediaMuted` on wrapper
   objects rather than on `dom::Element`, and did not initialise `muted = true`
   when an HTML `<video muted>` or `<audio muted>` was created by the HTML
   parser, XML parser, or `cloneNode` (HTML §4.8.11.4). C++ selector matchers
   had no access to live `.muted`, `.play()`, `.pause()`, or `.load()` state,
   nor did mutating `.muted` or playback state invalidate style/layout caches.
3. **`StyleResolver::matches_simple_selector` defaulted unhandled pseudo-class
   names to `true`**:
   Once `SelectorList::parse` accepted the fifteen pseudo-classes, `CssParser`
   retained positive rules such as `div:playing { width: 99px }` or
   `div:seeking { width: 99px }`, and without explicit branches in
   `StyleResolver::matches_simple_selector` every unhandled pseudo-class fell
   off the `if / else if` chain to `return true;`.

## What changed

Phase 1141 adds all fifteen pseudo-classes to `SelectorParser` and evaluates
them identically in `SelectorList` and `StyleResolver`:

- `:open` matches HTML `<details>` and `<dialog>` elements carrying a
  no-namespace `open` attribute.
- `:playing`, `:paused`, and `:muted` match HTML `<video>` and `<audio>`
  elements from live `m_media_paused` and `m_media_muted` flags stored on
  `Element` (initialised from creation-time `muted` attributes in HTML, XML,
  and `cloneNode`, updated by `HTMLMediaElement` bindings, and invalidating
  layout and the DOM tree version on transitions).
- `:-webkit-any-link` shares `Pseudo::Link` with `:link` and `:any-link`,
  matching HTML `<a>`/`<area>` elements with no-namespace `href` and SVG `<a>`
  elements with no-namespace `href` or XLink `href`.
- `:seeking`, `:stalled`, `:buffering`, `:volume-locked`,
  `:picture-in-picture`, `:future`, `:past`, `:current`,
  `:active-view-transition`, and `:-webkit-autofill` parse as non-functional
  pseudo-classes of specificity `(0, 1, 0)` and evaluate to `false` in both
  matchers.

On `#1119`'s `cs` trial page against Chromium 158 (`2,715` lines), differences
fall from `811` on `main` to `715` (`mended 96, LOST 0`), recovering all `30`
lost width lines and all `15` `querySelector` control lines. See
[Phase 1141](../phases/1141-fifteen-pseudo-classes-in-selectors-and-cascade.md).
