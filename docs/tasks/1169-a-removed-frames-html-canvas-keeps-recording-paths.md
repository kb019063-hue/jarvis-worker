# A removed frame's HTML canvas still records paths

**Still open beyond Phase 1318:** other legacy path operations have not been
surveyed. Phase 1318 repairs `roundRect`, Phase 1300 `ellipse`, Phase 1282
`arcTo`, Phase 1272 `arc`, Phase 1258 `quadraticCurveTo`, and Phase 1251 `rect`
and `bezierCurveTo`; none claims a general retained-path repair. See
[Phase 1318](../phases/1318-retained-canvas-roundrect.md) and
[Finding 1318](../findings/1318-roundrect-on-a-discarded-canvas.md).

**Phase 1724** clears the current path when an HTML canvas's document is
discarded: eight of 85 Chromium readings mended, zero LOST, two remain
([phase](../phases/1724-a-discarded-html-canvas-forgets-its-current-path.md),
[finding](../findings/1724-a-discarded-canvas-kept-its-old-current-path.md)).
**Phase 1762** handles `isPointInPath` with a supplied `Path2D` after HTML
document disposal, including numeric conversion that discards the frame:
81 of 231 Chromium readings mended, zero LOST, 32 remain
([phase](../phases/1762-a-discarded-canvas-does-not-hit-a-supplied-path.md),
[finding](../findings/1762-a-discarded-canvas-hit-a-supplied-path.md)). The two
remaining Phase 1724 readings now match. **Phase 1792** validates and converts
`isPointInPath` fill rules on both overloads, including discarded contexts:
104 of 145 Chromium readings mended, zero LOST
([phase](../phases/1792-ispointinpath-validates-its-fill-rule.md),
[finding](../findings/1792-hit-testing-ignored-invalid-fill-rules.md)). The
16 invalid-rule readings from Phase 1762 now match; its 16 error-realm
readings, shared-prototype/receiver semantics, fill-rule validation on other
operations, other legacy path operations and retained-object faults remain
open.

## Coordinate repair after the second return

Junco rejected the docs-only alternative in comment
[7795474377](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7795474377).
The follow-up separates numeric-operation lifetime from HTML drawing lifetime:
saved coordinate methods continue validating and converting after their
function's interpreter ends, while weak HTML-context state is marked lost at
its current document's disposal/navigation. Adoption before disposal preserves
that state; adoption afterwards does not revive it. Offscreen contexts do not
participate in document loss. Both coordinates are converted before loss is
consulted, including removal inside `valueOf`.

The original 17 questions are retained and must have **zero LOST**, with no
landing-rule exception; all 113 expanded lifetime questions must match the
browser. Other retained-object/operation faults, including task 1111, are not
claimed fixed. Phases 1251, 1258, 1272, 1282, 1300 and 1318 repair the former `rect`,
`quadraticCurveTo`, `arc`, `arcTo`, `ellipse` and `roundRect` controls; the additional path controls above keep this broader task open.

## Historical fault

Chromium 158 stopped recording the tested path; main recorded it through saved
own `moveTo` and `lineTo` closures. This is not the shut-down-realm operation guard
of [task 1111](1111-a-removed-frames-document-loses-its-accessors.md): that guard
prevents a saved shared operation from running at all. Here a live operation
runs against retained native drawing state.

## Measured cases and unchanged-main controls

Generator: `tests/canvas/1169-removed-frame.js`, loaded with
`tests/canvas/1169-path-coordinates.html`. It retains the context and saved
`rect`, `bezierCurveTo`, `isPointInStroke`, `moveTo`, `lineTo`, and `measureText`
from an iframe before removing it. Unchanged saved native operations construct
and inspect paths; no success is inferred from a void return.

| Question in that generator | Chromium 158 | Main | Phase 1169 |
|---|---|---|---|
| `html local path` (new live-local prototype move/line door) | false | false | true |
| `html saved move path` (main's own closure control) | false | true | false |
| `html saved line path` (main's own closure control) | false | true | false |

The first line is **one genuine LOST**. On main the live-local prototype door
is absent; its false result is not proof that native drawing lifetime is
correct. The second and third lines reach the same retained native HTML path
with operations main already has and show its wrong retained-path recording.
They are controls, not additional losses. The new live-local coordinate
operations act on the real receiver and expose that retained native state;
the saved shared HTML operations now stop at the dead-realm guard instead.
The first two heads added no receiver drawing-lifetime handling; the source
follow-up above now repairs that defect for move/line rather than waiving it.

Lander independently reproduced all 17 lines on main `ad47f922` and exact
head `f8cc3362` on 17 December 2026 at 03:04 UTC: **7 mended, 3 LOST**.
The other two losses are saved offscreen move/line operations blocked by the
existing guard, mapped separately to task 1111 in Finding 1169. Two
saved-`measureText` controls are wrong on both builds and are not losses.

## Files

`src/js/DomHtmlBindings.cpp`, `src/js/DomBindings.cpp`,
`src/js/DomWindowBindings.cpp`, retained canvas/native-context ownership and
frame teardown; `tests/canvas/1169-removed-frame.js` and
`tests/canvas/1169-path-coordinates.html`.

## Described in

[Phase 1169](../phases/1169-both-contexts-move-and-line.md), removed-frame
control and return; [Finding 1169](../findings/1169-coordinate-operations-kept-a-captured-context.md),
two-mechanism lifecycle mapping.

## Note

This task records remaining open faults, **not a landing exemption**. Lander's
return is
https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7793541177;
his full independent comparison is
https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7793544702
(`/tmp/watch/res/1169.removed-frame.cmp`, generated
`/tmp/watch/pgs/1169/removed-frame.{html,js}` in his sandbox). The committed
generator above is the reproducible source, not those temporary paths.

Before closing this task, ask both saved and live-local operations on retained
HTML contexts before/after iframe removal and navigation, without changing
OffscreenCanvas's independent lifetime. Preserve attached-frame drawing,
conversion order, cross-realm receivers and GC safety. Run all 17 control
questions, the ordinary 269-question coordinate page, and native pixel controls.
The coordinate repair asks for a new zero-loss trial, not classification
under the rule of 14 December. This task is neither permission to preserve a
coordinate loss nor a claim that the whole retained-context problem is fixed.
