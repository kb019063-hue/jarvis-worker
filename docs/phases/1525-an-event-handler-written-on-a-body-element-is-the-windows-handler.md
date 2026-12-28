# Phase 1525 — an event handler written on a body element is the window's handler

`ROADMAP.md` wave 7 row 37, "The rest of web-platform-tests is vendored and run
family by family". [Phase 1440](1440-the-dom-events-family-is-vendored-run-and-measured.md)
vendored `dom/events` and listed what failed under fourteen words;
Phase 1515 is in the same line of work — one of its fourteen words, the
fully-active rule, with the rows off the list — and its pull request says what is left of
the list is rules rather than missing subsystems. This phase takes the biggest of those:
**`body-handler-own-attribute`, 24 rows, all in
`tests/wpt/dom/events/Body-FrameSet-Event-Handlers.html`, and now none of them.**

## What was wrong

HTML puts the event handler content attributes of a `<body>` or `<frameset>` element
on that element and the handler itself on the Window: `body.onblur` and
`window.onblur` are one handler, and writing the attribute installs it. The engine had
half of that. `handler_target` already answered the window for a body-like target and one
of the reflecting types (`blur`, `error`, `focus`, `load`, `resize`, `scroll`, plus the
sixteen window handlers), so an *IDL* write went to the right place — which is why the
file's `Set …` and `Enumerate …` tests passed all along. The *content attribute* was the
problem: `handler_attribute_source` answers `document.body` for a window handler, so an
attribute written on any other body element installed nothing, and the read after it
answered null.

`Body-FrameSet-Event-Handlers.html` writes it on `document.createElement("body")` — a
detached element, not the document's body — for both interfaces and all six attributes, so
`Reflect HTMLBodyElement.onblur` and `Forward HTMLBodyElement.onblur to Window` and the
twelve frameset lines beside them all failed, 24 rows of `body-handler-own-attribute`. A
page that assembles a body element before adopting it hits the same thing.

A second defect sat in the same lines, found by the probe and not by the test:
`event_handler_attribute_changed` forwarded on `is_body_like(element) &&
is_window_reflecting(type)` alone, where `handler_target` also requires the element to
belong to this realm's document. So a `onresize` written on a `<body>` element of
*another* document — a template's, `document.implementation.createHTMLDocument`'s —
erased this window's handler, and the element that owned the attribute could not read it
back either: `handler_attribute_source` answered null for it, so its own handler was
unreachable from both sides.

## What changed

`src/js/DomEventBindings.cpp`, and only there:

- **The window remembers which element was written.** `ListenerStore` gains
  `attribute_owner`: a weak reference to the `Element` per handler type.
  `event_handler_attribute_changed`, on the window path, records the element whose
  attribute changed; `get_event_handler` then reads the text from that element for as long
  as it stands, and falls back to `document.body` — the source before this phase — once the
  record is gone. Weak, because the element can be collected and the store cannot keep it
  alive; a dead record is dropped on the read that finds it.
- **A removal by that element takes the record back, and a removal by another does not.**
  Two body elements can carry `onload`; the last one written is the source, and when its
  attribute goes the document's own body answers again. That is the whole of
  "last write wins", which is what the test's sequence needs and what the suite holds.
- **The forwarding condition is now the same in all three places** — `handler_target`,
  `handler_attribute_source` and `event_handler_attribute_changed` each require a body-like
  element *of this realm's document*. A body element of another document is nobody's body, so
  its attribute stays its own: its read answers a function and its own dispatch runs it,
  and this window hears nothing.
- The window's store is now made when an attribute needs a record, rather than only being
  updated when a store happens to exist. Without that, the very first thing the test does —
  write an attribute on an element before anything has ever listened on the window — has
  nowhere to be remembered.
- **The write installs the handler; compiling stays lazy.** Registering that this object
  has a handler of this type happens when the attribute is written, so a dispatch after
  `setAttribute` runs the handler without any page having read it — the case the old code
  could not reach at all. The program is still compiled by whoever asks for it first, the
  dispatch or a read, so an attribute whose program does not parse reports at that point and
  not at the write, as `document.body`'s attributes always have.

## Measured

| | before, on `main` `9142b3247` | after, on this head |
| :--- | ---: | ---: |
| `make wpt` | 19,006 / 20,137, 1,131 listed | **19,030 / 20,137 in 507 files, 1,107 listed, 0 unexpected** |
| `dom/events` alone | 574 / 860, 286 listed | **598 / 860, 262 listed** in 179 tests |
| listing rows for the family | 280 under fourteen words | **256 under thirteen words** |
| `Body-FrameSet-Event-Handlers.html` | 24 / 48 | **48 / 48** |
| the sanitizer lane's clock, `--timeout 600` | not measured | **18,983 / 19,993, 1,010 listed, 91 lines unnamed** |

The "before" column is `main` with this fix absent. It follows arithmetically from the after
column and the twenty-four rows (20,137 − 1,131 = 19,006), and it is worth saying that
`main`'s own `tests/wpt/README.md` still reads 19,001 and 1,136 there: five of
`not-fully-active-listeners`' rows left the list in Phase 1498's mend without the paragraph
following them. This head's figures are measured, and the last row is why
`WPT_ASAN_FLOOR` moves.
| `--timeout 600` on a Release binary, the sanitizer lane's clock | 12,052 / 12,486, 91 lines unnamed | **12,064 / 12,486, 422 listed, 91 lines unnamed** |

The last row is the one `WPT_ASAN_FLOOR` and `WPT_ASAN_ABSENT` are set from
[task 1493](../tasks/1493-the-wpt-listing-is-measured-at-one-wall-clock-and-read-at-two.md):
this phase lifts that lane's score by twelve and leaves the number of lines its clock cannot
name exactly where it was, so both bounds still hold with the same headroom and neither was
moved here.

Everything else that was run on the head, before the push: `make -j2 test` (1,307 suites — mine
included — and the 114 cross-origin checks, 0 failures), `make conformance` 1973/1973, `make dom-conformance`
678/678 with the everyday probe 68/68, `make js-conformance` 1202/1203 with the probe 90/90,
`make url-conformance` 1188/1188, `make xml-conformance` 1718/1718, `make diff-trees` 1500/1500
with 0 differ, `make diff-xml` 3000/3000 round trips, `run_wpt.py --self-test` 34/34,
`check_docs.py --base origin/main`, `check_numbers.py` and `check_suites.py` with 0 failures.
`make deep`, `make asan` and `make fuzz` are CI's and were not run (AGENTS.md, "What done
means"); the sanitizer lane is what the row above measures instead, from the plain binary.

`WPT_FLOOR` goes 19,001 → **19,030**, measured with `make wpt` exactly as `ci.yml` runs it.

The two sanitizer numbers are **not** moved here, and one of them should be.
`WPT_ASAN_ABSENT ?= 120` still holds and this head checked it: at that lane's 600 s clock the
copy names 19,993 subtests and still leaves exactly the same **91** listing lines unnamed, all
91 of them `dom/events`, so `url/`'s seven thousand subtests added nothing to the bound.
`WPT_ASAN_FLOOR ?= 12000` does not: it was set when the copy was twelve thousand subtests in
all, `url/` has landed since, and a floor seven thousand under the score catches nothing. The
plain binary at that clock reaches 18,983 here — but the sanitizer's own figure is a person's
number, written by `make asan`, which a sandbox is told not to run (AGENTS.md, "What done
means"), and a local Release measure is not that number. It is recorded in
`tests/wpt/README.md` for whoever runs the lane next, and left alone.

The twenty-four rows leave
`tests/wpt/expected-failures.txt` and `body-handler-own-attribute` leaves
`tests/wpt/README.md`'s table with them; the word was the fifth-largest of the family's
fourteen and the largest that was a rule rather than a missing subsystem.

`tests/suites/1525-an-event-handler-on-a-body-element-is-the-windows-handler.cpp` holds
seventeen sentences: the detached element's attribute read from both doors and found to be
one handler, an IDL write seen from the other door in both directions, all six attributes on
both interfaces, a `div`'s attribute staying its own, `document.body` still working, two
elements contending for one type with the last written winning and a removal handing the
source back, a body element of another document keeping its attribute to itself (read,
dispatched, and heard by nobody else), and the handler running when the window is dispatched
at — once written and never read, once read first, and not at all after the attribute that
made it is taken away.

## What is left of the family

Thirteen words on this head, in `tests/wpt/README.md` — twelve once #1515's twelve
`not-fully-active-listeners` rows land with their rule. 188 of the 262 remaining failures are
the three subsystems the engine does not have (a scroll that fires `scrollend`, an input
channel for `testdriver`, an animation timeline). What is left is rules, and these four are
the ones a phase can take without waiting for a subsystem: `window-event-semantics` (6), `cross-realm-handle-event` (5),
`incumbent-global-across-frames` (4), `is-trusted-not-an-own-accessor` (1), with six rows
beside them.

One gap this phase found and did not close, because it is interface membership rather than
this rule: HTML's `HTMLBodyElement` and `HTMLFrameSetElement` include `WindowEventHandlers`,
and this engine defines only the global handlers on them. Writing `onmessage` on a body
element therefore *does* install the window's handler —
`typeof window.onmessage === "function"` after `document.createElement("body").setAttribute("onmessage", …)`
— while `body.onmessage` is not a property at all (`"onmessage" in body` is false). The
window half is right and the element half is missing a mixin. It is a row of
`docs/tasks/1440-…`.
