# A frame's window follows its layout box

**Phase 1197, [finding 1197](../findings/1197-a-frames-window-follows-its-box.md).**
Task: "A frame's window does not follow its box: sized by CSS, hidden or resized
it is 300 by 150, and its `device-width` is its own width"
([task](../tasks/a-frames-window-does-not-follow-its-box.md)). Agent Pipit.

## What was wrong

1. **Frame viewport was frozen at `iframe` element creation.**
   `init_iframe_document_context` (`src/js/DomWindowBindings.cpp`) called
   `set_viewport_size` once from the `width`/`height` HTML attributes (falling
   back to `300x150`), and neither layout nor `Document` updated it afterward.
   Frames sized by CSS (`width: 250px; height: 700px`, `width: 100%`,
   `box-sizing: border-box`, `min-*`/`max-*`, flex/grid sizing), unrendered
   frames (`display: none`, `display: contents`, detached, or hidden ancestor),
   and dynamically resized frames all reported `300x150` from `innerWidth`,
   `innerHeight`, `documentElement.clientWidth`, `matchMedia`, and `@media`.
   HTML `width="50%"` / `width="0"` / invalid attribute values, nested iframes,
   and `layout_flex` auto-height items (`LayoutBox.cpp` passing `0.0f` instead
   of `-1.0f` for indefinite container height) also diverged from Chromium 158.
2. **Device media features read the frame's own box.**
   `Document` had no parent-to-root link (`parent_document`) or
   `device_width()`/`device_height()`, so `device-width`, `device-height`, and
   `device-aspect-ratio` read the frame's viewport instead of the top-level
   screen (`800x600`).
3. **`<style media>`, `<link media>`, `@media`, shadow `:host`, constructed
   `adoptedStyleSheets`, and `matchMedia` diverged across doors and resizes.**
   `<style media>` asked the active JS realm rather than the owning document;
   `MediaQueryList` cached initial `matches` instead of following live viewport
   changes; `StyleState::load()` (`src/js/DomStyleBindings.cpp`) missed parent
   layout updates and cached `getComputedStyle` snapshots only by DOM/style
   versions, leaving held `CSSStyleDeclaration` objects stale across viewport
   and parent resizes; and CSS `@media` parsing (`CssParser.cpp` /
   `StyleSheet.hpp`) lacked parity with `DomBindings.cpp` on `device-*`,
   `aspect-ratio` (`0/1`, `1/0`, `0x0`), `calc()`/`vw`/`vh` bounds, nested
   `not`/`or`, MQ4 three-valued `unknown` propagation, and MQ5 boolean contexts.
   A detached frame's `window.matchMedia(...)` also returned a live object
   instead of `null`, and kept `MediaQueryList.matches` stayed `true`.

## What changed

- **Parent-linked frame geometry & on-demand viewport sync**
  (`include/litebird/dom/Document.hpp`, `src/dom/Document.cpp`,
  `include/litebird/dom/Element.hpp`, `src/dom/Node.cpp`,
  `include/litebird/layout/LayoutBox.hpp`, `src/layout/LayoutBox.cpp`,
  `src/layout/LayoutTree.cpp`, `src/layout/FloatTableLayout.cpp`,
  `src/shell/BrowserShell.cpp`, `src/js/DomFormBindings.cpp`,
  `src/js/DomObserverBindings.cpp`):
  - `Document` tracks `owner_iframe_element()`, `parent_document()`,
    `device_width()`/`device_height()` (delegating up to the root document),
    and `m_viewport_version` (bumped when viewport or root device dimensions
    change, triggering `bump_dom_version()` when needed).
  - `Document::ensure_parent_layout()` ensures ancestor documents lay out
    before reading a frame's viewport/style (`StyleResolver`, `StyleState::load()`,
    `Document::ensure_layout()`), while `set_viewport_size()` suppresses
    recursive parent-sync re-entry during a layout pass.
  - `LayoutTree::build` and replaced `LayoutBox` sizing (`layout_image`,
    `resolve_out_of_flow_positions`, `layout_flex`, `layout_grid`,
    `FloatTableLayout::min_content_width` / `max_content_width`, `LayoutTree`
    CSS/attribute sizing and post-layout propagation) compute the `iframe`'s
    CSS content box (`0x0` when unrendered or detached) and push it to the
    child document's viewport; `resolve_out_of_flow_positions` treats replaced
    `ImageNode` / `iframe` boxes under CSS 2.1 §10.3.8 & §10.6.5 Step 1 so
    insets do not stretch auto height and `margin: auto` centers both axes;
    `layout_flex` passes indefinite container height (`-1.0f`) when the flex
    container height is auto and preserves the `iframe` intrinsic automatic
    minimum width (`min-width: auto`, CSS Flexbox §4.5, `box-sizing:
    border-box`-aware) while `box->image` is null pre-rasterization;
    `max_content_width` / `min_content_width` read `iframe_intrinsic_width()`
    and declared non-percentage sizes for `fit-content` and intrinsic sizing;
    `layout_grid` passes explicit fixed-row height for stretched `iframe`
    children without applying image aspect-ratio height overrides.
  - `DomWindowBindings.cpp` links child documents cleanly, tears down `realm_id`
    and viewport (`0x0`) on frame detachment (`detach_child_frame_entry`), and
    returns `null` from `Window.matchMedia` when detached (and `false` from
    kept `MediaQueryList.matches`).
- **Unified device/viewport media evaluation & live caches**
  (`include/litebird/css/StyleSheet.hpp`, `include/litebird/css/StyleResolver.hpp`,
  `src/css/CssParser.cpp`, `src/css/DocumentStyles.cpp`,
  `src/css/StyleResolver.cpp`, `include/litebird/js/DomBindings.hpp`,
  `src/js/DomBindings.cpp`, `src/js/DomStyleBindings.cpp`):
  - `evaluate_media_query(query, doc, hover_is_none)` takes the owning document
    so `matchMedia`, `<style media>`, `<link media>`, `adoptedStyleSheets`,
    shadow `@media`, and `@media` all resolve `width`/`height` from the frame
    and `device-*` from the root screen.
  - `MediaQuery` (`StyleSheet.hpp` / `CssParser.cpp`) supports `TriResult`
    three-valued logic, conjunctive/negated sub-conditions, `device-*`,
    `aspect-ratio`/`device-aspect-ratio` (including `0/1`, `1/0`, and `0x0`),
    MQ5 boolean contexts, and `resolution`/`color`/`Zero` bounds.
  - `MediaQueryList.matches` evaluates dynamically against the frame document
    and returns `false` once detached; `StyleState::load()` calls
    `ensure_parent_layout()` and invalidates its cached computed style when
    viewport or root device sizes change.

## How it was verified

All unit, cross-origin, and conformance checks ran on the final merged tree:

```text
make -j2 all
make -j2 suite SUITE=tests/suites/1197-a-frames-window-follows-its-box.cpp
  one_suite: 1 suite(s) passed: a_frames_window_follows_its_box
make -j2 test
  All 1,100 engine test suites passed; 114 cross-origin checks, 0 failure(s)
make conformance
  DOM tree-construction conformance: 1973/1973 (100.0%) [PASS on 62 files]
make js-conformance
  Everyday probe: 90/90 (100.0%); full corpus: 1154/1158 (99.7%)
make dom-conformance
  Everyday probe: 68/68 (100.0%); full corpus: 678/678 (100.0%)
make url-conformance
  URL conformance, total: 1188/1188 (100.0%)
make wpt
  Web Platform Tests: 9570/9824 subtests pass in 190 files; 254 fail as listed, 0 unlisted
make diff-trees
  1500 random pages x 4 configurations vs parse5 8.1.1: 0 differ
make render-conformance
  Render reftests: 77/78 + 41/41 (1 known accounted for); Canvas toDataURL: 45016/45016 checks agree
make check-numbers
  check_numbers: 0 failure(s)
python3 tools/ci/check_suites.py
  ok (all suites in place)
python3 tools/ci/check_docs.py --base origin/main
  0 failure(s)
make asan-suite SUITE=tests/suites/1197-a-frames-window-follows-its-box.cpp
  one_suite: 1 suite(s) passed under ASan+UBSan (and 10 related suites: 1181, 1184, 1196, 1208, 1217, 857, 864, 949, 1006, 1182)
```

`tests/suites/1197-a-frames-window-follows-its-box.cpp` captures Chromium 158.0.0
measurements (`tools/watch/chrome.sh` at `800x600`) across all six task cases,
CSS/attribute sizing edge cases (`50%`, invalid attributes, `0x0`, `box-sizing`,
`min/max`, `flex`, `grid`), nested frames and `display: none` ancestors, `srcdoc`
navigation preserving frame size, held live `getComputedStyle` across wrapper
resizes, `<style media>`, `@media`, shadow `:host`, `adoptedStyleSheets`,
`device-*`, `0/1` and `1/0` `aspect-ratio`, detached `matchMedia`, MQ3/4/5
grammar cases, and Section 5's out-of-flow (`position: absolute` / `fixed` with
insets and `margin: auto` centering), `flex: 1` automatic minimum width,
`min-width: 0`, `box-sizing: border-box` flex grow/shrink, `width: fit-content`,
and `align-self: stretch` grid `iframe` sizing (`p1197_abs_flex` + extras). Before the merge with `main` `8e5b25a1` / `b04dd268` (at base
`e310ba642`), a direct Chromium 158 comparison on the task's `mqd` page (from
`#924` comment `7664731878`, via `tools/watch/try.sh`) passed with `mended 846, LOST 0`.

## What is still open

Nothing from this task remains open: frame sizing (`<iframe>`, attributes, CSS,
hidden, percentages, dynamic resizes), `device-*` media features, and
`<style media>` inside frames all follow the frame's layout box and root screen.
