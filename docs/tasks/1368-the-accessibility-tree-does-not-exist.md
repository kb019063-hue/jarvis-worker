# The accessibility tree does not exist — what is left

Nothing in the engine says what a page means to somebody who cannot see it.
ROADMAP.md, Wave 6 row 34, says accessibility is "approximately zero".
(Read on 23 December 2026, at `2fcd5e95f`.)

## What is done

1. **ARIA reflection** — done in an earlier phase (Phase 1421):
   `element.ariaLabel`, `ariaChecked` and the other `aria-*` properties reflect
   their `aria-*` content attributes (null without them), and `role` reflects
   the `role` attribute. `docs/js/DomElementBindings.cpp`.
2. **Computed role** — done in Phase 1641 (this pull request, #1641):
   `element.computedRole()` returns the element's `role` attribute when set,
   else the HTML-AAM default role for the element (`<nav>` → navigation,
   `<main>` → main, `<button>` → button, `<h1>`–`<h6>` → heading,
   `<a href>` → link, …), else the empty string.
   `docs/phases/1641-computed-role-html-aam.md`,
   `docs/findings/1641-computed-role-html-aam.md`,
   `src/dom/AccessibleRole.{hpp,cpp}`,
   `src/js/DomElementBindings.cpp`,
   `tests/suites/1641-computed-role.cpp`.

## Still open, in an order where each can land alone and be measured

3. **The role of an element (context-sensitive defaults)** — done in Phase
   1714 (this pull request, #1714): `header`/`footer` are banner/contentinfo
   only outside a sectioning root, `li` is a listitem only in a list,
   `section`/`form` take their landmark role only when named, `th` is a
   rowheader only with `scope="row"`, and `img` with an empty `alt` is
   presentation. `docs/phases/1714-context-sensitive-roles.md`,
   `docs/findings/1714-context-sensitive-roles.md`,
   `src/dom/AccessibleRole.cpp`,
   `tests/suites/1714-context-sensitive-roles.cpp`.
   web-platform-tests `html-aam/` and `wai-aria/role/`.
4. **The name and the description** (Accessible Name and Description
   Computation 1.2): `aria-labelledby`, `aria-label`, the element's own
   (`<label>`, `alt`, `<caption>`), the contents, `title`. Not yet computed.
   web-platform-tests `accname/`.
5. **The tree**: the DOM without what is hidden (`aria-hidden`,
   `display:none`, `role=presentation`), with states and relations, printed by
   a flag such as `--dump-accessibility-tree`, so that it can be compared with
   Chromium's `Accessibility.getFullAXTree`. Not yet built.
6. **Handing it over**: the web interface (`--gui`) paints a page as an image,
   so a screen reader reads nothing. The tree written beside the image as real
   elements is the shortest way to somebody using it. Not yet wired.

## Files

New ones for the roles, the names and the tree (`src/dom/`);
`src/js/DomElementBindings.cpp` for the reflection; `src/main.cpp`,
`src/shell/WebBrowserServer.cpp`.

## Described in

ROADMAP.md Wave 6 row 34; WAI-ARIA 1.2, HTML-AAM 1.0, accname 1.2, HTML
"ARIA mixins"

## Note

Steps 3 and 4 are pure functions over the DOM and the computed style; step 5
builds the tree from them. Their tests ask through
`test_driver.get_computed_role` and `get_computed_label`, which the runner has
to answer: a small hook in `tools/conformance/run_wpt.py`. Nobody has measured
any of this yet: the first run is the starting number.
