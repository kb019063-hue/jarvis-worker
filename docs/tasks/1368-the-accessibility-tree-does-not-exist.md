# The accessibility tree does not exist

Nothing in the engine says what a page means to somebody who cannot see it.
`role` reflects its attribute; `ariaLabel` and the other ARIA properties are
`undefined`, `ElementInternals` does not exist, and nothing computes a name, a
description or a role. `grep -ri "a11y\|accessib" src include` finds nothing.
ROADMAP.md, Wave 6 row 34, says "approximately zero". (Read on 23 December 2026,
at `2fcd5e95f`.)

**Still open**, in an order where each can land alone and be measured:

1. **ARIA reflection**: `element.ariaLabel`, `ariaChecked` and the others are
   strings that reflect `aria-*` and are null without it. `role` is wrong in the
   same way: it answers `""` without the attribute. web-platform-tests has
   `html/dom/aria-attribute-reflection.html`.
2. **The role of an element**: its `role` attribute when that names one, and
   otherwise what HTML-AAM says the element is (`<nav>` a navigation, `<a>` a
   link only with `href`, `<header>` a banner only outside an article).
   web-platform-tests `html-aam/` and `wai-aria/role/`.
3. **The name and the description** of an element (Accessible Name and
   Description Computation 1.2): `aria-labelledby`, `aria-label`, the element's
   own (`<label>`, `alt`, `<caption>`), the contents, `title`.
   web-platform-tests `accname/`.
4. **The tree**: the DOM without what is hidden (`aria-hidden`, `display:none`,
   `role=presentation`), with states and relations, printed by a flag such as
   `--dump-accessibility-tree`, so that it can be compared with Chromium's
   `Accessibility.getFullAXTree`.
5. **Handing it over**: the web interface (`--gui`) paints a page as an image,
   so a screen reader reads nothing. The tree written beside the image as real
   elements is the shortest way to somebody using it.

## Files

New ones for the roles, the names and the tree (`src/dom/`);
`src/js/DomElementBindings.cpp` for the reflection; `src/main.cpp`,
`src/shell/WebBrowserServer.cpp`

## Described in

ROADMAP.md Wave 6 row 34; WAI-ARIA 1.2, HTML-AAM 1.0, accname 1.2, HTML
"ARIA mixins"

## Note

Steps 2 and 3 are pure functions over the DOM and the computed style, and their
tests ask through `test_driver.get_computed_role` and `get_computed_label`,
which the runner has to answer: a small hook in `tools/conformance/run_wpt.py`.
Nobody has measured any of this yet: the first run is the starting number.
