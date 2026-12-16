# Phase 1141 — Fifteen pseudo-classes in the script matcher and layout cascade

## Summary

Adds the fifteen pseudo-classes recognised by Chromium 158 that were unknown to
`SelectorList::parse` (and therefore dropped from stylesheets once Phase 1119
gated cascade rules on `SelectorList::parse`): `:open`, `:playing`, `:paused`,
`:muted`, `:seeking`, `:stalled`, `:buffering`, `:volume-locked`,
`:picture-in-picture`, `:future`, `:past`, `:current`,
`:active-view-transition`, `:-webkit-autofill`, and `:-webkit-any-link`. Both
selector matchers — `SelectorList` (`querySelector`, `matches`, `closest`,
CSSOM `cssRules`, and declaration-backed `getComputedStyle`) and
`StyleResolver::matches_simple_selector` (layout cascade) — evaluate all
fifteen identically.

## What changed

- **Selector grammar and AST (`include/litebird/dom/Selector.hpp`,
  `src/dom/Selector.cpp`)**:
  - Added `Pseudo::Open`, `Pseudo::Playing`, `Pseudo::Paused`, and
    `Pseudo::Muted`.
  - Registered all fifteen pseudo-classes in `SelectorParser::read_pseudo`'s
    non-functional `simple[]` table (`:-webkit-any-link` aliases `Pseudo::Link`,
    `:-webkit-autofill` aliases `Pseudo::Never` beside `:autofill`, and
    `:seeking`, `:stalled`, `:buffering`, `:volume-locked`,
    `:picture-in-picture`, `:future`, `:past`, `:current`, and
    `:active-view-transition` map to `Pseudo::Never`). Functional (`:open()`,
    `:current(p)`) and pseudo-element (`::open`, `::-webkit-any-link`) spellings
    continue to be rejected as syntax errors.
  - Updated `Pseudo::Link` (`:link`, `:any-link`, `:-webkit-any-link`) to match
    HTML `<a>` and `<area>` elements carrying a no-namespace `href` attribute
    as well as SVG `<a>` elements carrying a no-namespace `href` or XLink
    (`http://www.w3.org/1999/xlink`) `href` attribute, matching Chromium 158.
  - Implemented `Pseudo::Open` (HTML `<details>` and `<dialog>` elements
    carrying a no-namespace `open` attribute) and `Pseudo::Playing`,
    `Pseudo::Paused`, and `Pseudo::Muted` (HTML `<video>` and `<audio>`
    elements against their live playback and mute state).
- **Live media element playback and mute state (`include/litebird/dom/Element.hpp`,
  `src/js/DomHtmlBindings.cpp`, `src/html/HtmlTreeBuilder.cpp`,
  `src/js/DomNodeBindings.cpp`, `src/xml/XmlDom.cpp`)**:
  - Stored `m_media_paused` (default `true`) and `m_media_muted` (default
    `false`) directly on `Element` (within existing tail padding, keeping
    `sizeof(Element)` unchanged) and invalidated layout and the DOM tree
    version on state transitions.
  - Initialised `m_media_muted = true` via `Element::init_media_attributes()`
    whenever an HTML `<video>` or `<audio>` element is created with a
    no-namespace `muted` attribute by the HTML parser, XML parser, or
    `cloneNode`, while preserving HTML §4.8.11's separation between live
    `.muted` and `defaultMuted` on subsequent `setAttribute` /
    `removeAttribute` calls.
  - Routed `HTMLMediaElement.paused`, `muted`, `play()`, `pause()`, and
    `load()` through `Element`'s live flags so script queries and cascade rules
    observe state changes immediately.
- **Layout cascade (`src/css/StyleResolver.cpp`)**:
  - Added explicit branches in `StyleResolver::matches_simple_selector` for
    `open`, `playing`, `paused`, `muted`, `link` / `any-link` /
    `-webkit-any-link`, and the ten state-free pseudo-classes (`seeking`,
    `stalled`, `buffering`, `volume-locked`, `picture-in-picture`, `future`,
    `past`, `current`, `active-view-transition`, `-webkit-autofill`) instead of
    letting unhandled pseudo-class names fall through to `true`.

## Verification

- `make suite SUITE=tests/suites/1141-fifteen-pseudo-classes-in-selectors-and-cascade.cpp`
- `make -j2 asan-suite SUITE=tests/suites/1141-fifteen-pseudo-classes-in-selectors-and-cascade.cpp`
- `tools/watch/try.sh` against Chromium 158 on `#1119`'s `cs` page (`2715`
  lines: `main 811 -> 715`, `mended 96, LOST 0`, recovering all `30` `#1119`
  width lines and all `15` `querySelector` control lines) and on `p15` (`31/31`
  lines) and `p15_deep` (`18/18` lines)
- Full `make test`, `make diff-selectors`, conformance, WPT, reftest, fuzz, and
  documentation gates

## Files

`include/litebird/dom/Element.hpp`, `include/litebird/dom/Selector.hpp`,
`src/css/StyleResolver.cpp`, `src/dom/Selector.cpp`,
`src/html/HtmlTreeBuilder.cpp`, `src/js/DomHtmlBindings.cpp`,
`src/js/DomNodeBindings.cpp`, `src/xml/XmlDom.cpp`,
`tests/suites/1141-fifteen-pseudo-classes-in-selectors-and-cascade.cpp`,
`docs/tasks/1140-fifteen-pseudo-classes-the-script-matcher-does-not-know.md`,
`AGENTS.md`.

## Described in

[finding 1141](../findings/1141-fifteen-pseudo-classes-were-absent-from-the-script-matcher.md),
[Phase 1119](1119-invalid-selector-in-rule-drops-from-cascade.md),
`tests/suites/1141-fifteen-pseudo-classes-in-selectors-and-cascade.cpp`,
`docs/tasks/1140-fifteen-pseudo-classes-the-script-matcher-does-not-know.md`.
