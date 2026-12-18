# A `MessageEvent`'s `ports` is a frozen array, and its constructor converts `source` and `ports`

Found by the landing session on 11 December 2026, on the `init` page it wrote to
hold #1061 to every `init…Event`: 2940 lines, 259 mended and none lost, with 49
left that differed in one word — the browser's `ports` array is **frozen** and
this engine's was not, on `main` and with #1061 alike. Every way a page makes a
`MessageEvent` here made a writable array: `e.ports.push(port)` returned a length
where the browser throws, and `e.ports[0] = 7` was taken.

**What is asked**, of the four ways this engine makes a `MessageEvent` — `new
MessageEvent('m')`, the constructor given a list, `document.createEvent
('MessageEvent')` and `initMessageEvent` — eleven readings each: `isFrozen`,
`isSealed`, `isExtensible`, whether two reads are the same object, the own names,
the `length` descriptor, `push`, an index write, a `length` write,
`defineProperty`, and the array afterwards. Then the constructor's own
conversions: its four refusals of `ports`, its two sentences for `source` (a
non-event-target, and an event target that is neither a window nor a port), and
the order it reads the dictionary in, which a page with two failing properties
sees. Chromium 158.

**The mend the landing session's `mport` page asked for** (1151 lines; it lost 2
of them, both a frame's window given as `source`, and found that an iterable
given as `ports` with no end stopped the engine): a frame's window is a window in
both doors and in `view`; `convert_ports` reads one value at a time, so the first
value that is no port ends the reading after one `next`; and a field getter or an
`init…Event` asked of a receiver that is not its interface is an `Illegal
invocation`, before the argument count and before any conversion. `mport` and
`init` lose nothing.

**The mend the landing session's `brand` page asked for** (43 lines, lost 30:
the getter's and the `init…Event`'s brand walked the prototype chain, so a real
event whose prototype a page had set to `null`, or one a frame's realm made,
was refused where the browser reads it): the brand is `EventState::iface`, the
interface the event is, set where it is made — never the prototypes above it.
`brand` loses nothing, and `frw`, `mport` and `init` do not move.

**The mend the landing session's `frw` page asked for** (17 lines, lost 1: the
window of a frame a page had removed — the first mend asked the realm table for
a window, and a removed frame's realm is erased from it): a window is taken by
the object's own brand, `is_window_object` — a global object wears a
`WindowExotic` and nothing else does — so a kept window is a window after its
frame is gone, in both doors and in `UIEvent`'s `view`. `frw` loses nothing and
`mport`'s and `init`'s numbers do not move.

**Still open after this phase:**

- Four lines of `mport` are a case where the standard leads and the browser does
  not: an array with its own `Symbol.iterator` given as `ports`. This engine
  follows the iterator; Blink reads the array's elements.
- `Proxy` and `BroadcastChannel` are not defined in this engine (row 96), which
  is 26 more lines of that page.
- `initKeyboardEvent`, `layerX`/`layerY`, `EventTarget.prototype.when`, and the
  canvas half of row 96: open as Phase 1050 left them.

Three items of this list are taken up by
[Phase 1178](../phases/1178-a-missing-argument-names-its-operation-and-its-interface.md)
([finding 1178](../findings/1178-the-sentence-named-neither-the-operation-nor-its-interface.md)):
the message event a worker dispatches now carries the exported frozen
array (`Worker.cpp`), `require_args` writes the browser's sentence (a
method's `Failed to execute 'x' on 'X'`, a constructor's `Failed to
construct 'x'`), and `Illegal invocation` is the two words.

## Files

`src/js/DomEventBindings.cpp`, `src/js/DomWindowBindings.cpp`,
`include/litebird/js/DomBindings.hpp`,
`tests/suites/1076-a-messageevents-ports-is-a-frozen-array.cpp`. Phase
1178 added `src/js/DomBindings.cpp`, `src/js/Worker.cpp`,
`src/js/DomNodeBindings.cpp`, `src/js/DomFormBindings.cpp`,
`src/js/DomHtmlBindings.cpp`, `src/js/DomStyleBindings.cpp`,
`src/js/DomObserverBindings.cpp`, and
`tests/suites/1178-a-missing-argument-names-its-operation-and-its-interface.cpp`.

## Described in

[Phase 1076](../phases/1076-the-ports-of-a-messageevent-is-a-frozen-array.md),
[finding 1076](../findings/1076-the-list-a-page-could-write-to.md),
[Phase 1178](../phases/1178-a-missing-argument-names-its-operation-and-its-interface.md),
[finding 1178](../findings/1178-the-sentence-named-neither-the-operation-nor-its-interface.md).
HTML §10.2.8 (`MessageEvent`, `MessageEventInit`, `MessageEventSource`), Web IDL
§3.2.16–17 (dictionary member conversion, `FrozenArray`, `[SameObject]`), and
ECMA-262 §7.3.15 (`SetIntegrityLevel`).

## Checked on `main` at `e310ba6` (Phase 1187)

`Object.isFrozen(new MessageEvent("m", { ports: [] }).ports)` is `true`, and
the four doors make one frozen array each, as the mends above say.
[Phase 1187](../phases/1187-the-rows-that-were-already-done.md),
[finding 1187](../findings/1187-the-board-offered-finished-work.md).

**Still open:** the row's strike. `AGENTS.md` weighed 79,567 bytes against the 80,000 it may weigh when this phase measured it, and a strike adds 156, so two of the four rows this phase verified were struck and this one waits for 35 more bytes of room (`python3 tools/ci/check_docs.py`).

## Verified, not struck (Phase 1201)

`make verify-done-rows` asks this row's question of the engine — `true` — and that is Node v22.22.3's answer, so the defect is gone. The row cannot be struck: it is 627 bytes, a strike costs 132 more, and a row whose text is in a file may weigh 700 (`python3 tools/ci/check_docs.py`). Shortening it is the landing session's ([phase](../phases/1201-rows-that-were-done.md), [finding](../findings/1201-rows-that-were-done.md)).
