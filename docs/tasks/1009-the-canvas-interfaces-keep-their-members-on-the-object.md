# The canvas interfaces keep their members on the object: `CanvasRenderingContext2D.prototype` has 2 own names where the browser has 75, and `CanvasGradient`, `CanvasPattern`, `BroadcastChannel` and `SharedWorker` are not defined

Found by the landing session on 10 December 2026 on the page that tried
#1001 (a 2D context answers for its canvas; Virel) and #997 (a worker
realm exposes the event family; Sandpiper), and older than both. The
numbers are those of `main` with the two, which landed with that watch. On
`main` before them (`1ebde4d`) every line that differs here differed too,
and `CanvasRenderingContext2D` and `OffscreenCanvasRenderingContext2D`
were not defined at all: #1001 defined the two, each with `canvas` and
`constructor` on its prototype, which are the 2 of the table. In Chromium
158.

**What is asked**, of each of nineteen interfaces of the page: `typeof`,
the name and length of the constructor, the descriptors of the global and
of `prototype`, the parent, `Symbol.toStringTag`, a call without `new`,
`new` without arguments, the own names of the prototype with the kind of
each (a value, a getter, a setter; enumerable, configurable), and the
statics. Of 529 lines 285 differ.

| interface | here | own names of the prototype: Chromium, here | parent: Chromium, here | lines that differ |
| :--- | :--- | ---: | :--- | ---: |
| `CanvasRenderingContext2D` | a function | 75, 2 | Object, Object | 74 of 85 |
| `OffscreenCanvasRenderingContext2D` | a function | 74, 2 | Object, Object | 73 of 84 |
| `HTMLCanvasElement` | a function | 17, 6 | HTMLElement, HTMLElement | 12 of 27 |
| `OffscreenCanvas` | a function | 11, 6 | EventTarget, Object | 7 of 21 |
| `Path2D` | a function | 12, 1 | Object, Object | 12 of 22 |
| `ImageData` | a function | 6, 5 | Object, Object | 2 of 16 |
| `CanvasGradient` | not defined | 2, none | Object, none | 12 of 12 |
| `CanvasPattern` | not defined | 2, none | Object, none | 12 of 12 |
| `TextMetrics` | not defined | 11, none | Object, none | 21 of 21 |
| `Worker` | a function | 5, 0 | EventTarget, threw TypeError | 11 of 15 |
| `BroadcastChannel` | not defined | 6, none | EventTarget, none | 16 of 16 |
| `SharedWorker` | not defined | 3, none | EventTarget, none | 13 of 13 |
| `MessageEvent` | a function | 8, 6 | Event, Event | 3 of 18 |
| `EventTarget` | a function | 5, 4 | Object, Object | 2 of 15 |
| `UIEvent` | a function | 7, 5 | Event, Event | 3 of 17 |
| `MouseEvent` | a function | 26, 22 | UIEvent, UIEvent | 5 of 36 |
| `KeyboardEvent` | a function | 18, 17 | UIEvent, UIEvent | 2 of 28 |
| `DOMException` | a function | 29, 26 | Error, Error | 4 of 39 |
| `Event` | a function | 22, 23 | Object, Object | 1 of 32 |

**What it means for a page.** The methods and attributes of a 2D context
are properties of each context object here: `ctx.fillRect` is there, and
`CanvasRenderingContext2D.prototype.fillRect` is not, so a library that
wraps or tests the interface (`'filter' in CanvasRenderingContext2D.prototype`,
`Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype, 'fillStyle')`,
a patch of `prototype.drawImage`) finds nothing. The same holds for
`OffscreenCanvasRenderingContext2D`, `Path2D` (1 of 12),
`HTMLCanvasElement` (6 of 17) and `OffscreenCanvas` (6 of 11, and its
parent is `Object` where the browser has `EventTarget`). `Worker.prototype`
has no name of its own, and asking for its parent throws a TypeError.
`x instanceof CanvasGradient`, `CanvasPattern` or `TextMetrics` throws a
ReferenceError, since the three are not defined; neither are
`BroadcastChannel` and `SharedWorker`.

Smaller, on the same page: `Event.prototype` has `isTrusted` as a name of
its own (in the browser it is on each event); `EventTarget.prototype` has
4 names of 5, `MessageEvent.prototype` 6 of 8, `UIEvent.prototype` 5 of 7,
`MouseEvent.prototype` 22 of 26, `KeyboardEvent.prototype` 17 of 18,
`DOMException.prototype` 26 of 29, `ImageData.prototype` 5 of 6.

**The event half is done in Phase 1050** ([phase](../phases/1050-the-event-interfaces-keep-their-members.md),
[finding](../findings/1050-two-doors-for-one-value-and-four-missing-names.md)),
measured against Chromium 158: `isTrusted` is off `Event.prototype` (22 names,
the browser's 22), `MessageEvent.prototype` is 8 of 8 (`initMessageEvent`,
`userActivation`), `UIEvent.prototype` 7 of 7 (`pseudoTarget`,
`sourceCapabilities`), `MouseEvent.prototype` 24 of 26 (`fromElement`,
`toElement`), `KeyboardEvent.prototype` 17 of 18 (`initKeyboardEvent` still
open), `EventTarget.prototype` 4 of 5 (`when` still open),
`DOMException.prototype` 26 of 29 and `ImageData.prototype` 5 of 6 —
the last two in `src/js/DomBindings.cpp`, which #924 and #1024 already
change, so they were not done in passing.

Beside it, eight lines about a canvas that are wrong on `main` and with
#1001: a `for … in` over a context finds 68 names (the browser 74);
`getContext('bitmaprenderer')` is `null`; a context has no
`getContextAttributes`; a canvas has no `transferControlToOffscreen`.

**To see it.** For each name `N` of the table:

```js
function kind(d) { return !d ? 'none' : ('value' in d ? 'value:' + typeof d.value + (d.writable ? ' w' : '') : (d.get ? 'get' : '') + (d.set ? ' set' : '')) + (d.enumerable ? ' e' : '') + (d.configurable ? ' c' : ''); }
var C = window[N], names = Object.getOwnPropertyNames(C.prototype).sort();
console.log(N + ': how many own names => ' + names.length);
names.forEach(function (m) { console.log(N + ': own ' + m + ' => ' + kind(Object.getOwnPropertyDescriptor(C.prototype, m))); });
var p = Object.getPrototypeOf(C.prototype); console.log(N + ': parent => ' + (p === Object.prototype ? 'Object' : p.constructor.name));
```

`tools/watch/try.sh DIR/NAME` runs such a page in the browser, on `main`
and with a change. A change that moves the members to the prototypes must
keep what the object answers: `ctx.fillRect`, `'fillStyle' in ctx`, and
every line of the canvas lanes (`make render-conformance`).

## Phase 1019: TextMetrics only

[Phase 1019](../phases/1019-a-measured-text-has-the-textmetrics-interface.md)
([finding](../findings/1019-measured-text-was-a-writable-bag.md)) resolves the
TextMetrics portion, not the rest of the original interface survey above.
HTML and offscreen `measureText()` results now have their realm's
nonconstructible `TextMetrics` interface and readonly, enumerable/configurable
prototype getters. All twelve existing numeric measurements are preserved;
the two em-height attributes are retained as HTML specifies them, though the
pinned Chromium omits them. Snapshots retain no canvas or context and remain
valid after context changes/collection. Window, non-Window, and real
classic/module-worker globals expose the interface (including worker `self`).
The renderer, numeric measurement and shaping are unchanged.

**Still open:** every non-TextMetrics part of this task: context-member
migration, `CanvasGradient`/`CanvasPattern`, `Path2D`, the HTML/offscreen canvas
API gaps, `Worker`, `BroadcastChannel`, `SharedWorker`, and the event-interface
shape differences. The table and counts above are the historical observation
before Phase 1019. The canvas-interface task is not closed or struck out.

## Phase 1037: CanvasGradient only

[Phase 1037](../phases/1037-canvas-gradients-have-their-interface.md)
([finding](../findings/1037-gradients-were-plain-objects-with-captured-methods.md))
adds the nonconstructible, realm-local CanvasGradient interface and shared
branded `addColorStop`, exposed in Window and workers/self. DOM HTML and
offscreen linear/radial/conic factories keep their native geometry and paint
payloads while returning objects on that prototype. Missing arguments,
non-finite offsets, invalid ranges and invalid colours throw without adding a
stop. The native red/green and independent browser/main/candidate trial are
recorded in the phase. After Lander caught four clone regressions, intrinsic
host state preserves `DataCloneError` from both structured-clone paths:
repaired source `291831f5` passes the same 752-answer page (358 mended,
zero LOST) and a wider 1734-answer clone page (218 mended, zero LOST).
The expanded own page mends 253 answers and 162 real PNG samples, zero LOST;
canonical own sanitizer, 955 suites + 114 cross-origin checks, twelve broad
gates, strict 119-page pixels and seven exclusive fuzz lanes all pass again
after integrating main `879df67` as `643a4ed6`.
The older offscreen restored-style read remains explicitly queued in
[task 1037](1037-an-offscreen-context-reads-the-wrong-paint-after-restore.md).

Only CanvasGradient is addressed here. CanvasPattern, context members,
Path2D, canvas-element gaps and all noncanvas interfaces above remain open.
The historical survey table is not a new measurement of today's prototypes.
