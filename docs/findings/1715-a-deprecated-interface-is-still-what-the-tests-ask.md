# Finding 1715: a deprecated interface is still what the tests ask

Vendoring `hr-time` (Phase 1715) listed eight failing subtests and none of them
is a clock that runs wrong. Three of the eight, and the shape of the other five,
come down to decisions about what this copy and this engine should be carrying,
so they are written here rather than buried in a table of reasons.

## 1. `performance.timing` is deprecated, specified, and shipped

Three rows are listed as `no-performance-timing`: `performance-tojson.html` reads
`performance.toJSON().timing` and `performance.timing.toJSON()`, and two of
`test_cross_frame_start.html` read `performance.timing.navigationStart` and
`.loadEventStart` through the frame's window.

The interface those tests want, `PerformanceTiming` (21 timestamps) and its
companion `PerformanceNavigation` (`type`, `redirectCount`), is Navigation Timing
Level 1, from 2012. [Navigation Timing
2](https://w3.org/TR/navigation-timing-2/) supersedes it with
`PerformanceNavigationTiming`, a `PerformanceEntry` in the performance timeline
whose values are relative to the navigation and high-resolution; it keeps the old
two interfaces in a section introduced with "kept here for backwards
compatibility" and "Authors should not use the following interfaces", and
`Performance` still declares them:

```webidl
partial interface Performance {
  [SameObject] readonly attribute PerformanceTiming timing;
  [SameObject] readonly attribute PerformanceNavigation navigation;
};
```

So the three-way split that usually tells a listing what to do — the engine is
wrong, the test is wrong, the standard moved — does not apply. The test is not
ahead of the standard and the standard has not dropped the interface; MDN marks
`performance.timing` deprecated and reports full support in Chrome, Edge,
Firefox, Safari, IE and Opera, and the test is not `.tentative`, which in this
copy's vocabulary means upstream does not expect it to move. **An engine that
means to load real pages will meet `performance.timing` in a year-2015 analytics
snippet on its first day.** That is the argument for binding it.

The argument against is that it is a *second* clock with the opposite
conventions: `DOMTimeStamp`, milliseconds since the Unix epoch, absolute and
whole-millisecond, `0` for a phase that has not happened, and `navigationStart`
defined as the moment the *previous* document's unload prompt ended. Phase 1549
spent its effort making `now()` and an event's `timeStamp` one reading of one
time origin, on a 5 µs grid, relative. `PerformanceTiming` asks the engine to
keep the fetch phases it does not currently record (`domainLookupStart`,
`connectEnd`, `secureConnectionStart`) and to expose them in a unit the rest of
`Performance` has moved away from.

What it would actually cost, given the binding Phase 1549 left behind:
`performance.timing` is `[SameObject]`, one object per realm, and every attribute
is `timeOrigin + <relative moment>` for a phase the loader already passes, or `0`.
The engine has a `Document` with a parser that knows when it started and a `load`
event that knows when it fired, so `navigationStart`, `fetchStart`, `domLoading`,
`domInteractive`, `domContentLoadedEventStart/End`, `domComplete`,
`loadEventStart/End` — ten of the 21, and the two the tests read — are
readable today without inventing a new timing source. The network-phase ten are
the expensive half. A first cut that answers the ten and reports `0` for the
network phases is honest to the spec (0 means "not yet / not available") and
would turn `no-performance-timing`'s three rows green, because all three read the
ten.

## 2. Two families now want `idlharness.js`

`hr-time/idlharness.any.js` reports one `(harness)` failure, `no-idlharness` —
the same row `url/idlharness.any.js` has carried since Phase 1457. The file needs
`/resources/idlharness.js` and `/resources/WebIDLParser.js`, which this copy has
never taken.

That is now two families, and the harness is family-agnostic: any future
`idlharness.any.js` — `dom/`, `fetch/`, `html/`, `FileAPI` — would report the
same row until it is vendored. Vendoring two resources buys a class of
conformance (does the interface exist, is the attribute readonly, does the
operation take this many arguments) that no other test in the copy checks, at the
price of two files that are read by the runner's shim like `testharness.js` is.
It is also a risk worth naming: `idlharness.js` asserts against IDL text it
fetches, and the runner would have to serve `.idl` files, so this is a runner
change as much as a copy change. That is why it is a decision and not a row.

## 3. A file the runner cannot discover measures nothing

`hr-time/window-worker-timeOrigin.window.js` is vendored and manifested, and
`is_test_file()` does not name it: the runner takes a `.any.js` or a page, and a
`.window.js` is neither. `url/` keeps four of them and `dom/events` six the same
way, so **eleven files across three families** sit in the tree contributing to no
number, and nothing in `make wpt` says so.

This is not an argument to delete them — a copy that has been pruned to only what
one runner can execute is no longer the copy upstream publishes, and the day the
runner grows a worker global they are the work. It is an argument for the
scoreboard to admit them: a line in the runner's output naming how many vendored
test-shaped files it did not discover, so that "N files" is never read as
"everything in the tree was run". The copy already records such things in prose
when it notices them — `docs/metrics.json` says of `dom/events` that "three files of
the family are in the tree and not in the run", for the different reason that their
subtest names move with the wall clock — and prose is how it says nothing at all
about the eleven.
