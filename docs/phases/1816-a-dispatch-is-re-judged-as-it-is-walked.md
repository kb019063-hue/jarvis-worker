# Phase 1816: A dispatch is re-judged as it is walked

**What was wrong.** Phase 1803 stopped the listeners of a detached realm's
targets, and asked the question once, before the first listener ran. Chromium
158.0.0 asks it at every listener: a listener that removes the frame takes the
listeners after it with it — on the same target, and on the rest of the event's
path. The engine ran them all.

| the page | Chromium 158.0.0 | before | after |
| :--- | :--- | :--- | :--- |
| a plain `EventTarget` of a frame's realm, two listeners; the first removes the frame | `["first"]` | `["first", "second"]` | **`["first"]`** |
| an element of the frame's document; a capture listener on the document removes the frame | `["capture"]` | `["capture", "target", "bubble"]` | **`["capture"]`** |
| a node made in a frame's realm, adopted into the page, frame removed mid-dispatch | `1` | `2` | **`1`** |
| the same three listeners with the frame left in the tree | all run | all run | **all run** |

**The mend.** One file, `src/js/DomEventBindings.cpp`. Phase 1803's test for a
detached target becomes `target_is_detached()`, a function of its own, and
`invoke_listeners()` asks it twice: when it reaches a path entry, and again
before each listener of that entry. The path is still built and `target` and
`currentTarget` still read as on any dispatch.

**Measured.**

| | before | after |
| :--- | :--- | :--- |
| `make test`, `a_dispatch_is_re_judged_as_it_is_walked` | fails at the assertion | **passes** |
| `make wpt` | 20,336 / 20,856, 520 listed as failing | **20,339 / 20,856, 517 listed, 0 unlisted** |
| `WPT_FLOOR`, `docs/metrics.json`, README row | 20,336 | **20,339** |
| `tests/wpt/README.md`, `not-fully-active-listeners` | 4 subtests | **1** |
| the 1498, 1688, 1739, 1759, 1781 and 1803 suites | pass | **pass, each alone** |

The three subtests that came off the list are the vendored suite's own test of
this rule, named in
[finding 1816](../findings/1816-a-dispatch-is-re-judged-as-it-is-walked.md).

**What it did not make.** One subtest of `not-fully-active-listeners` is left:
a document its iframe has *navigated away from* is no longer fully active
either, and `document_is_detached_frame` only knows a frame that left the tree —
that wants the navigation to mark the document it replaced, which is a different
piece of machinery. Click activation on a retained tree is still unmeasured
(finding 1498's other half); the canvas context-loss, the interface-object hiding
and the 32-realm cap of row 1111 are untouched, and `AbortSignal.any()` is still
#1681's.

**A note on the sandbox.** The full local `make test` here is subject to the
rotating worker-startup flake and to timing suites failing under load (Phases
1620/1647/1666/1688/1739/1759/1781/1803); CI's `Build & unit tests` is where the
whole run is judged.
