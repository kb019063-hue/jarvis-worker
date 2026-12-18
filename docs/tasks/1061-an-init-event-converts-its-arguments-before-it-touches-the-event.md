# An `init…Event` converts its arguments before it touches the event

Found by the landing session on 11 December 2026, on Junco's page in the watch
that landed #1050: of 313 lines, 194 were mended and 30 were **LOST**, every
one of them in `initMessageEvent`. #1050's own suite asked what the method
*writes* and the seven answers it leaves alone with fewer arguments; it never
asked what happens to the event when an argument is refused, so the order of
the two halves — convert, then set — was never measured. It was wrong: the
fields were set first.

**What is asked**, of every `init…Event` on `Event`, `UIEvent`, `MouseEvent`,
`MessageEvent` and `CustomEvent`: with an argument that fails to convert at
each position in turn (an object whose `toString` and `valueOf` both throw for
the strings, a number and a plain object for `source`, a document for `view`,
the four refusals of the `ports` list, a number for `relatedTarget`), the error
the browser throws *and* every field of the event afterwards; a call with no
arguments at all; and a call on an event that is being dispatched, with a good
argument and with one that throws. Chromium 158, and `main` before #1050,
leave the event exactly as it was in every one of those cases.

**Still open after this phase:**

- `require_args`'s sentence for a missing argument is the engine's, not the
  browser's (`Failed to execute 'MessageEvent.initMessageEvent': …` against
  `Failed to execute 'initMessageEvent' on 'MessageEvent': …`). It is one
  function in `src/js/DomBindings.cpp` used by every method in the file;
  changing it moves every suite that quotes one, so it is a task of its own.
- `KeyboardEvent.prototype.initKeyboardEvent` and `layerX`/`layerY` on
  `MouseEvent.prototype`: taken up by [Phase 1074](../phases/1074-an-init-event-keeps-its-event-on-a-refused-argument.md)
  and [finding 1074](../findings/1074-an-init-event-keeps-its-event-on-a-refused-argument.md),
  which lists what remains open of them (sticky boxes, scrolled views,
  rotate and scale transforms, `DragEvent`, the BigInt literal).

## Files

`src/js/DomEventBindings.cpp`,
`tests/suites/1061-an-init-event-converts-every-argument-before-it-sets-one.cpp`.

## Described in

[Phase 1061](../phases/1061-every-argument-is-converted-before-the-event-is-touched.md),
[finding 1061](../findings/1061-the-throw-came-after-the-set.md).
Phase 1074 ([phase](../phases/1074-an-init-event-keeps-its-event-on-a-refused-argument.md),
[finding](../findings/1074-an-init-event-keeps-its-event-on-a-refused-argument.md)) took up
`initKeyboardEvent` and `layerX`/`layerY`.
Web IDL §3.2 (the conversions that run before an operation's body), HTML
§10.2.8 (`initMessageEvent`), UI Events §3.5 (`initUIEvent`, `initMouseEvent`).

## Checked on `main` at `e310ba6` (Phase 1187)

The order this row is about -- every argument converted before one field is
set -- is in the tree since Phase 1061, and the two leftovers listed above are
not this row's: the `require_args` sentence is Phase 1178's, and
`initKeyboardEvent`, `layerX` and `layerY` are Phase 1074's, whose finding lists
what of them remains.
[Phase 1187](../phases/1187-the-rows-that-were-already-done.md),
[finding 1187](../findings/1187-the-board-offered-finished-work.md).

**Still open:** the row's strike. `AGENTS.md` weighed 79,567 bytes against the 80,000 it may weigh when this phase measured it, and a strike adds 156, so two of the four rows this phase verified were struck and this one waits for 35 more bytes of room (`python3 tools/ci/check_docs.py`).

## Struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `TypeError data=1` — and that is Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
