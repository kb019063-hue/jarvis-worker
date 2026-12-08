# A closed tree was shown to `composedPath()`, and two answers a browser gives from the object itself

**Finding 946.** Three answers one page of the landing session measured
against Chromium 158 on 8 December 2026, all from the same place —
`src/js/DomEventBindings.cpp`:

1. **`composedPath()` returned the whole stored path.** The dispatch
   algorithm builds the path through a closed shadow root (it must: the
   event travels), and `composedPath()` handed every listener the same
   clone, whatever the listener could see. DOM §2.9 takes out the nodes
   the *current target* cannot see: for a listener on the host of a
   closed tree that is the tree's root and its contents, so Chromium
   answers `div > body > html > document > window` where this engine
   answered `b > #shadow-root > div > …`. The filter belongs at the
   call — the current target is per listener — not at dispatch.

2. **An `on…` attribute's handler was compiled through the global
   `Function` constructor,** which names its functions `anonymous` (and
   whose source prints `event\n)`). A browser compiles the attribute's
   source as a function *named after the attribute*:
   `function onclick(event) {\n1\n}`.

3. **`isTrusted` was only a getter on `Event.prototype`.**
   `Object.getOwnPropertyNames(new Event('x'))` answered nothing where
   Chromium answers `isTrusted`: it is `[LegacyUnforgeable]`, an own
   accessor of every event object — enumerable, not configurable, no
   setter — reading the trust the dispatch gave the event.

The fix is three sentences in one file: a visibility test over the path
at the `composedPath()` call, `compile_handler` evaluating
`(function on<type>(event) { … })` instead of calling `Function`, and
`new_event` defining the own accessor. Documented in
`docs/phases/946-composedpath-hides-a-closed-tree.md`; the suite is
`tests/suites/946-composedpath-hides-a-closed-tree-and-events-name-their-parts.cpp`,
and with all three mutated out it fails at its first assertion.
