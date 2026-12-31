# The `hr-time` family lists three gaps now that it is vendored

Phase 1715 vendored `hr-time` — 8 tests, the 3 resources they load and one
`.window.js` the runner does not discover, all at the pin — and 11 of its 19
subtests pass at first run. The 8 that do not are four words, and they are three
engine gaps and one missing tool. Take any one alone; the others stay listed.

**1. `performance.timing` and `performance.navigation` are not bound** — 3
subtests, listed as `no-performance-timing`. `performance-tojson.html` reads
`performance.toJSON().timing` and `performance.timing.toJSON()`; two of
`test_cross_frame_start.html` read `performance.timing.navigationStart` and
`.loadEventStart` through an `<iframe>`'s window. Phase 1549 bound
`Performance` — `now()`, `timeOrigin`, `toJSON()`, `EventTarget` — and its
`toJSON()` deliberately answers `{timeOrigin}` alone. The interface is Navigation
Timing 1, deprecated in Navigation Timing 2 and shipped by every engine, so
binding it is a compatibility decision, not a bug fix:
[finding 1715](../findings/1715-a-deprecated-interface-is-still-what-the-tests-ask.md)
§1 gives both sides and the size of a first cut — ten of the 21 attributes are
readable today from what the loader and the parser already record
(`navigationStart`, `fetchStart`, `domLoading`, `domInteractive`,
`domContentLoadedEventStart`/`End`, `domComplete`, `loadEventStart`/`End`), and all
three rows read only those; the network-phase ten are the expensive half and
`0` is a legal answer for them. Files: `src/js/DomWindowBindings.cpp` (beside
`setup_performance`), `include/litebird/js/DomWindowBindings.hpp` if a `PerfTiming`
state is needed, `src/net/ResourceLoader.cpp` only for the network phases.

**2. `URL.createObjectURL` is not a function** — 2 subtests, listed as
`no-object-url`, and the reason `timeOrigin.html`'s worker rows cannot run at all.
Both `async_test`s build `new Worker(URL.createObjectURL(new Blob([script])))`;
`Blob` is bound in `src/js/DomFileBindings.cpp`, `URL` in
`src/js/DomUrlBindings.cpp`, and nothing joins them: there is no object-URL store,
so a blob has no address a fetch could return. `clamped-time-origin.html`'s row is
the same worker path behind its first assertion. The feature is bigger than the
family: `window-worker-timeOrigin.window.js` waits on it, and so does most of
`FileAPI/`, which is why it is worth its own number rather than a line here.
Files: `src/js/DomUrlBindings.cpp` (the store), `src/net/ResourceLoader.cpp` or
wherever a `blob:` scheme is resolved, `src/js/Worker.cpp` (a worker started from
one).

**3. `self.crossOriginIsolated` is not a global, and `now()` is not coarsened** —
2 subtests, listed as `no-cross-origin-isolation`: `timing-attack.html` and
`clamped-time-origin.html` both load a script whose *first* assertion is
`assert_equals(self.crossOriginIsolated, false)`. `src/js/DomEventBindings.cpp`
says so out loud where the default-passive cluster explains why it did not take
the clamping branch. Binding `false` is half the row: the rest of
`timing-attack.js` then requires two readings of `performance.now()` to differ by
nothing or by at least 100 µs, and Phase 1549 clamps to a 5 µs grid for every
page. The 100 µs grid belongs to a *non*-isolated context — an isolated one (COOP
+ COEP) gets 5 µs, which is what the engine already has — so the work is the
isolation flag plus a per-agent grid, not a change to `now()` itself. Files:
`src/js/DomWindowBindings.cpp` (the global), `src/js/DomEventBindings.cpp` or
wherever the time origin's grid is set.

**4. `/resources/idlharness.js` is not in the copy** — 1 subtest, listed as
`(harness)` `no-idlharness`, the second time this word is earned:
`url/idlharness.any.js` has carried the same row since Phase 1457. Taking
`idlharness.js` and `WebIDLParser.js` buys a class of check no other test in the
copy makes, for every family after this one, and it is a runner change as much as
a copy one, because the harness fetches the `.idl` text it asserts against —
[finding 1715](../findings/1715-a-deprecated-interface-is-still-what-the-tests-ask.md)
§2.

One of the family's rows is not the engine's to fix and says so in the copy:
`hr-time/window-worker-timeOrigin.window.js` is vendored and manifested and never
run, because `is_test_file()` takes a `.any.js` or a page. `url/` keeps four of
them and `dom/events` six the same way. The finding's §3 asks for a count of them in the runner's
output, so that "N files" is never read as "everything in the tree was run".
