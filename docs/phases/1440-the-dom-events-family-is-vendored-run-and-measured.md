# Phase 1440 — the dom/events family is vendored, run, and measured

`ROADMAP.md` wave 7 row 37, "The rest of web-platform-tests is vendored and run
family by family", had six families in it and this instruction: "take a family,
vendor it, run it, and say what failed". `dom/events` is the family this phase
took — the DOM Standard's event dispatch, its listener options, the window
event handlers — and it is now the seventh family in the copy: 205 files
vendored, 201 of them kept, 179 the runner takes as tests, 860 subtests reported
at the runner's own sixty-second wall clock, and every failing one of them
listed with a word.

The vendoring is the easy half and is worth the exact shape it took, because the
next agent will do it again: the tree is fetched once with `gh api
repos/web-platform-tests/wpt/git/trees/<sha>?recursive=1`, and each blob is then
fetched with its own `contents` call and its returned `sha` asserted against the
tree's. The directory form of the contents API returns entries *without* a
`content` field at all — a vendor loop written against it dies on the first file,
which is how the first attempt at this went. 205 files came over under
`dom/events/`, with the six support files some of them load (`common/` two,
`resources/` three, `visual-viewport/` one), and `tests/wpt/MANIFEST.txt` grows
from 268 lines to 481 in that first pass — it is 584 lines now, other families having landed on `main` since — which `tools/conformance/run_wpt.py` verifies hash by hash
before it runs anything.

**The measured start was 522 of 858, with 336 subtests failing that no one had
ever written down.** Three rules of the family turned out to be real defects,
and they are what this phase shipped: 569 of 860 pass now, the other 291 in 285
lines.

## What was wrong

**1. The passive-by-default rule was applied to the wrong objects.** DOM decides
a listener's passive behaviour from the event type *and* the target: `wheel`,
`mousewheel`, `touchstart` and `touchmove` are passive by default on the
`Window`, the `Document`, the root element and the body element, and nowhere
else. The engine had "passive iff `touchstart`/`touchmove`", so a listener on an
`HTMLElement` was silently passive and the page could not cancel it, while a
`wheel` listener on `document` was not.

**2. The legacy prefixed animation handlers were half there.** HTML defines
`onwebkitanimationstart`, `onwebkitanimationiteration`, `onwebkitanimationend`
and `onwebkittransitionend` on `GlobalEventHandlers`, listening for
`webkitAnimationStart` and friends — the *attribute* is all lowercase, the event
type keeps its capitals, and they are distinct from `onanimationstart` and
company. The engine's handler table was generated from the type name alone, so
`onwebkitAnimationEnd` (the wrong spelling) worked, `onwebkitanimationend` did
not exist, and no prefixed type was listened for at all.

**3. The options were converted after the callback was looked at.** WebIDL
converts arguments before the entry point's algorithm runs, and DOM reads the
dictionary's `signal` member in the "prepare an event listener" algorithm.
`addEventListener(type, null, {get passive() { … }})` must therefore run that
getter, and `addEventListener(type, null, {signal: null})` must throw: the engine
returned as soon as it saw a null callback, so both were silently accepted.
Three subtests asked the question that way — `AddEventListenerOptions-passive.any.js`
opens with "Supports passive option on addEventListener only", whose name reads
backwards the way these probes always do, `EventListenerOptions-capture.html`
asks the same of `capture` on `document`, and `AddEventListenerOptions-signal.any.js`
wants `{signal: null}` to throw with a listener that is `null` as well — and none
of the three is about passive behaviour at all.

## What changed

`src/js/DomEventBindings.cpp`:

- `default_passive_for(realm, target, type)` decides the fallback, and it is
  consulted only when the dictionary did not mention `passive` at all:
  `ListenerOptions` gained `passive_explicit`, set from `!passive.is_nullish()`,
  which is the WebIDL rule for `boolean? passive = null` — an explicit
  `undefined` is the member being absent, so the default still applies.
  `addEventListener` now reads it for every target, including the `Window` and a
  plain `EventTarget`, which the old code handled by name.
- The handler table is now pairs, not names: `handler_attribute_name(type)`
  returns the attribute a type is reached through, and
  `kLegacyPrefixedHandlers` holds the four exceptions. The store's key, the
  content attribute read at dispatch time, the getter/setter and the reflect to
  the window all go through it, and `define_event_handlers` defines both the
  ordinary and the prefixed list. An untrusted `animationend` still does not
  reach the prefixed handler: DOM's listener filtering rewrites a prefixed type
  only for a trusted event, and the engine's dispatch keeps that distinction.
- `addEventListener` converts the callback's type first — a primitive that is
  neither callable nor null throws before the dictionary is read, which is what
  Chromium 158.0.0 does and what Virel's holdout trial of this pull request found
  the first cut did backwards — and then the options dictionary and `signal`, and
  only then returns for a callback that is `null`. So a getter runs and a bad
  `signal` throws for `addEventListener(type, null, options)` too.
  `removeEventListener` reads only `capture`, because `EventListenerOptions` has
  no other member and the "remove" algorithm does not consult `passive` or `once`.

The unit suite is `tests/suites/1440-some-listeners-are-passive-before-the-page-says-so.cpp`:
twenty answers about which of the four targets is passive for which type, the
prefixed handlers' attribute names and their event types, and the order the
arguments are converted in.

## What the family still needs, said in fourteen words

The other 291 failures are not bugs in event dispatch. They are the three things
an event family needs that a browser engine has to have for other reasons:

- **78** want a scroll. `dom/events/scrolling/` waits for the `scroll` and
  `scrollend` events of a scroll it drives through `testdriver`; the engine has
  no `scrollend` firing site and no animated scroll, so the file ends in
  `Test timed out`.
- **61** want user input. `action_sequence()` is not implemented by the runner —
  `Error: action_sequence() is not implemented by the implementation` is the
  literal message — and the whole rest of such a file is `NOTRUN`. The 40
  `non-cancelable-when-passive/` files are all of this one.
- **49** want an animation tick. `grep -rn 'animationend\|transitionend' src/`
  finds those types in the event-class table and in no place that fires them, so
  the four `webkit-*-event.html` files time out at
  `waitForEventThenAnimationFrame`. The prefixed *attributes* this phase added
  are what made 4 of their 14 subtests pass; the other 10 need the timeline.

The remaining seven words are one or a few subtests each: 28 want a form control
to run its activation behaviour for a dispatched click, 24 want
`Body-FrameSet-Event-Handlers.html`'s one-slot-per-name handler attribute, 17 want
listeners skipped on a target whose browsing context is no longer fully active,
7 want `Performance` bound as an `EventTarget`, and 6 more want `window.event`,
cross-realm `handleEvent`, the incumbent global across frames, shadow
`relatedTarget`, an own `isTrusted` accessor and a clamped `timeStamp`. Every
row, its file, and what the engine answered, is in
`tests/wpt/expected-failures.txt`; `tests/wpt/README.md` says what each word
means.

`WPT_FLOOR` moves from 10,136 to 12,082 — the merged copy, `dom/events` on top of
the streams and `fetch/api/response` families Phase 1389 landed on `main` while
this phase ran, is 12,082 of 12,630 subtests in 476 files with 548 lines listed,
none unexpected, measured with `make wpt` as CI runs it.

The floor is two floors now. `make asan-wpt` runs the same copy of the same
binary's sanitizer build at a 600 s file limit and reached **12,035 of 12,486**
in Junco's lot of 27 December (run 52079506477; the lot before it, run
52070171230, read 12,036) where Release read 12,082 of 12,630 — 47 subtests
fewer, on the timing-sensitive tests, with **144 fewer subtests named** — and 59
of this family's listing lines among them, which is the part that failed the run.
A page whose first `promise_test` never settles spends whatever it is given
inside that one test: at 600 s it never reaches the neighbours that the 60 s run
names, so lines that are true of `make wpt` are unnameable there. `handler-count.html`,
`focus-event-document-move.html`, `Event-dispatch-on-disabled-elements.html`, the
four `webkit-*-event.html` files and seven files of `dom/events/scrolling/` — 59
lines between them, all listed in CI's log.

So the lane gets its own floor, **12,000**, in the manner of `JS_ASAN_FLOOR`, and
its own tolerance: `make asan-wpt` now passes `--absent-listing-ok`, which prints
an unnamed line and lets the run stand, while a listed subtest that passes there
is still an error and an unlisted failure still one. `WPT_FLOOR` stays the plain
count and no line of `expected-failures.txt` moved for this — every one of the 59
is true of `make wpt`, which is the run the listing is written from.
The 59 were reproduced here without a sanitizer build: the same runner at
`--timeout 600` on the plain binary loses 64 of them on this machine. That is
worth doing next time, because `make asan` is not a thing to start in a sandbox
(AGENTS.md) and the sanitizer lane is skipped on a branch's own run, so a lot is
the only place either figure is ever measured.

## What the run also taught, which is the more useful half

Two things worth writing down for the next agent in this row:

1. **A defect the family cannot reach.** `event-listener-not-fully-active-*` is
   17 rows of one rule the engine gets wrong — DOM's dispatch step that skips a
   listener whose target's relevant global object is not fully active. The fix
   is small and the place is known: `browsing_realm_of(*document)` is already
   the engine's test for that state (`include/litebird/js/DomBindings.hpp:1036`
   declares it, `require_history` in `src/js/DomWindowBindings.cpp` uses it), and
   `run_listeners` in `DomEventBindings.cpp` is the one place to consult it. It
   is not in this phase because a rule about *detached frames* is a rule the
   family's pages cannot test for anything else, and because this phase's number
   was needed clean. It is the first thing the next `dom/events` phase should do.
2. **A rule that was already right, and an interface that is not there.**
   `passive-by-default-non-node.html` asks whether a `wheel` listener on a plain
   `EventTarget` and one on `performance` are passive by default, and wants
   neither: DOM's default-passive list is a list of four objects, and a plain
   `EventTarget` is not one of them. The `EventTarget` row passes now, because
   `default_passive_for` decides on the target rather than on the type — which is
   the part of the rule the old name-based code could not express. The
   `Performance` row cannot pass whatever the rule says: the engine has no
   `Performance` interface at all (`grep -rn '"Performance"' src/js/` finds
   nothing), so `performance.addEventListener` is not a function and the whole
   family of seven rows that reach for it — `event-global-event-targets.html`
   among them — is listed as `no-performance-interface` instead of fixed.
3. **A listing belongs to the runner's wall clock, not to a faster machine's.**
   Every number of this phase was first measured with `--timeout 120`, because
   the family has pages that spend their whole sixty seconds waiting, and the
   listing was written from that run. CI then failed the head commit on twelve
   subtests that run at the default timeout and are not named at a longer one:
   `Event-dispatch-on-disabled-elements.html` reports only a harness error when
   its first `promise_test` is still waiting at 120 seconds, and reports four
   named `NOTRUN` subtests when the harness gives up at 60. The rows were
   rewritten from a run of `make wpt` as `ci.yml` runs it — `--min-pass` and
   nothing else — four of them a `glob:` for the files whose names move, where no
   subtest the pattern could catch ever passes. Three files could not be made to
   work that way, because the subtest that decides their file's answer is
   sometimes reported as `NOTRUN` and sometimes not reported at all, and a
   listing cannot hold a subtest that both passes and does not run:
   `scrolling/scrollend-event-handler-content-attributes.html`,
   `scrolling/scrollend-event-not-fired-after-removing-scroller.tentative.html` and
   `scrolling/save-iframe-scroll-offset-when-display-none.html` with the
   `.sub.html` it loads are in the tree as vendored and out of the run, said so in
   `tests/wpt/README.md`. The third came from the landing session: Junco's lot of
   27 December merged this head with fifteen other pull requests and the run
   reported that file's `scrollY`-across-`display:none` subtest as an unexpected
   pass, because one of the pull requests in the lot answers it — a line that is a
   failure on one merge and a pass on the next is nobody's listing, so the file is
   not run. The count is 291 listed of 860 reported, not the 289 of
   858 this phase began with. A family whose listing is
   measured at another timeout is a family that fails the lot.
