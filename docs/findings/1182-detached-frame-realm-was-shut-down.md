# Finding 1182: the detached frame's realm was shut down

## What was wrong

`iframe.remove()` tore the child realm down the moment the element left the
tree: `note_iframe_connected` erased the frame's entry and dropped the only
shared pointer to its interpreter, and `shutdown_realm` then removed the
realm from the realm table. A page that kept the frame's window, document or
an element of the document still held the wrappers — the single GC heap keeps
those objects alive — but the prototypes that carried their accessors were
the realm's, and the realm was gone: every accessor answered `undefined`,
`getComputedStyle` objects of the child realm stopped answering, a saved
constructor or closure could no longer run, and `eval` on the kept window
failed. The browser keeps the realm of a removed frame alive: the document
loses its view (`defaultView` `null`), `location` and both `getSelection`
doors, `history` refuses with `SecurityError`, and everything else —
including the retained window's `closed`, `document`, `postMessage`,
`setTimeout`, `console`, `eval` and constructors the page saved — goes on
answering.

## What changed

Phase 1182 keeps a removed frame's interpreter alive instead of dropping it.
`detach_child_frame_entry` marks the child realm `detached`, detaches its own
child frames recursively, and moves the interpreter into the root realm's
`WindowPart::detached_frames`. `browsing_realm_of` of a detached realm's
document answers null, which is what the not-fully-active doors read:
`Document.location`'s receiver check, `selection_object`, the detached
`history` `SecurityError`, the detached getters (`defaultView`, `closed`,
`parent`, `top`, `frameElement`, `length`, `document`), `postMessage`
accepted but undelivered, and `requestAnimationFrame`/`setTimeout`/
`setInterval`/`requestIdleCallback` scheduled but never fired. Timers and the
function-caller lifetime guard on a detached interpreter keep the engine from
running work for a document that is no longer active.

The retention is bounded. A realm carries a heap and its bindings, and the
engine has one global GC heap, so a page holds at most 32 detached realms
(`kMaxDetachedFrames`); the oldest beyond the cap is stamped `closed` and
released exactly the way `main` released every one of them at once. Frames
whose window or document the page never exposed are still released at once.
A page that removes more than 32 frames and then uses one of the earliest
loses it the way it does on `main` today; that is the cap's own divergence
from the browser, which keeps a removed window alive while a reference to it
is held, and is written down here rather than hidden.

## Verification

The suite `tests/suites/1182-detached-frame-realm.cpp` is red on `main` at
its first detached accessor and green with this source. Its 103 lines are
Chromium 158's, line for line, through the probes named in its header. The
independent pages, run in the browser, on `main` `311889eed0` and on this
source through `tools/watch/try.sh`:

| Page | Lines | main wrong | mended | LOST |
|---|---:|---:|---:|---:|
| `1111-windowless` | 89 | 3 | 3 | 0 |
| `1111-child-realm` | 31 | 6 | 6 | 0 |
| `1154-removed-frame` | 19 | 6 | 5 | 1 |
| `1139-rf` | 18 | 13 | 11 | 0 |
| `1182-frame-matrix` | 57 | 57 | 54 | 0 |
| `1182-frame-more` | 5 | 5 | 5 | 0 |
| `1182-frame-history` | 6 | 6 | 6 | 0 |
| `1182-frame-sel` | 4 | 2 | 2 | 0 |
| `1182-frame-detail` | 10 | 2 | 2 | 4 |
| `1182-frame-events-and-async` | 19 | 11 | 2 | 3 |
| `1182-frame-docopen` | 2 | 2 | 0 | 0 |
| `1182-iface` | 12 | 3 | 3 | 2 |
| `1182-navigate` | 8 | 0 | 0 | 0 |
| `1182-canvas-control` | 5 | 4 | 0 | 0 |

99 mended, 10 lost. The `1182-frame-events-and-async` page also shows six `nav1`
lines missing on the candidate that the browser prints: the candidate fires
an `srcdoc` frame's `load` after the external script, where the browser fires
it before, so the page's deferred list is flushed empty. The dedicated
`1182-srcdoc-nav` probe shows the same answers once the check waits for the
load — the browser and the candidate agree that the navigation replaces the
document, detaches it (`defaultView` `null`, `location` `null`, mended from
`main`, which kept the old document's `location`), and keeps the window.

## Still open — the ten lost lines and the cap, classified before landing

All ten lost lines are cases where the browser does teardown work `main`
does not, and `main` matches the browser in them only by accident, its
realms already dead:

- **The removed frame's canvas 2D context is context-lost** in Chromium 158
  (1 lost line of `1154-removed-frame`, 2 left lines of `1139-rf`, 4 left
  lines of `1182-canvas-control`). The control is `1182-canvas-control`,
  which asks the same thing by a door `main` already has and shows `main`
  wrong in 4 lines, mended 0, LOST 0: on `main`, a kept canvas context of a
  removed frame still strokes, reports points in its path and returns dash
  values where the browser has lost the context. This is the row of phases
  1139 and 1154, `1111-a-removed-frames-document-loses-its-accessors`, no
  new one.
- **The browser suppresses the listeners of a detached window** (4 lost
  lines of `1182-frame-detail`, 2 of `1182-frame-events-and-async`, 2 left lines of
  `1182-frame-matrix`): a dispatch on a removed frame's element or window runs
  nothing in the browser, where DOM §2.10 dispatch does not ask whether the
  target's ScriptState is alive. `main` fires nothing because its realms are
  dead, not because it suppresses. No control on `main` shows a fault, so
  this cannot land under the existing-fault rule; it is Lander's to say
  whether the browser is the one that deviates.
- **The browser hides interface objects it has not been asked for yet** (2
  lost lines of `1182-iface`, 1 of `1182-frame-events-and-async`, 1 left line of
  `1182-frame-matrix`): `fw.Event` and `fw.Node` read `undefined` on a detached
  window in Chromium 158, while a constructor saved before the removal keeps
  working in both engines, and `main` answers `undefined` because its realms
  are dead. No control on `main` shows a fault; Lander's to say, each time.

`document.open` and `document.write` on the retained document are left as
`main` has them (2 left lines of `1182-frame-docopen`): both are wrong on a live
document on `main` already — the `1182-docopen-live` control shows `main`
answering `undefined`/`false` where the browser returns the document and
writes — so their detached answers are main's own and not this phase's.

The cap is its own sentence: a page that removes more than 32 frames and
then uses one of the earliest answers as `main` does. The browser keeps a
removed window alive while a reference to it is held, whatever the page's
other frames did; this engine cannot see references, only realms, and holds
the newest 32. The costs are measured in the phase (`Controlled costs`
there): each retained realm is live data the single GC heap walks, which is
where the +232% of the two churn pages and the bounded 214 MB come from.
Parking a detached realm's heap, or a generational heap, is the next row's
work, not this phase's.
All other realm-lifetime work — navigation teardown of nested frames,
`ScriptState`-like listener suppression, interface-object hiding,
cross-realm `EventTarget` brand checks (`Illegal invocation` on
`EventTarget.prototype.dispatchEvent.call`, left as `main` has it) — remains
open and unchanged.
