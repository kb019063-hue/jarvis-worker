# Finding 1816: The question was asked once, before the first listener

Phase 1803 taught the dispatch to skip the listeners of a detached realm, and
asked the question **once**, just before the first listener ran. Chromium 158.0.0
asks it again at every listener, and the difference shows the moment a listener
is the thing that detaches the realm — which is what the vendored suite's own
tests of this rule do.

**The browser's rule**, from the three tests the change un-listed (all in
`dom/events`):

| the page | Chromium 158.0.0 | engine before | engine after |
| :--- | :--- | :--- | :--- |
| a plain `EventTarget` of a frame's realm with two listeners; the **first** removes the frame | `["first"]` — the second does not run | `["first", "second"]` | **`["first"]`** |
| an element of the frame's document; a **capture** listener on that document removes the frame | `["capture"]` — neither the target's nor the bubble listener runs | `["capture", "target", "bubble"]` | **`["capture"]`** |
| a node created in a frame's realm and **adopted** into the page, with the frame removed during the dispatch | listeners stop at the adoption | count `2` where the page wanted `1` | **`1`** |
| the same three listeners on a frame that stays | all three run | all three | **all three** |

The third line is the interesting one: the *realm* a node was made in and the
*document* it is in decide different questions, and a node adopted into a
removed frame's document stops running listeners even though its own realm is
alive. That fell out of asking the question again, not out of a rule about
adoption.

**The mend.** `target_is_detached()` is now a function of its own in
`src/js/DomEventBindings.cpp` (Phase 1803's test, lifted out of the dispatch),
and `invoke_listeners()` calls it twice: once when it reaches a path entry, and
once before each listener of that entry. Nothing else changes — the path is
still built, `target` and `currentTarget` still read as on any dispatch, and the
listener that did the removing still runs.

**Measured.**

| | before | after |
| :--- | :--- | :--- |
| `make wpt` | 20,336 / 20,856, 520 listed | **20,339 / 20,856, 517 listed, 0 unlisted** |
| `dom/events` `not-fully-active-listeners` | 4 subtests | **1** |
| new suite `a_dispatch_is_re_judged_as_it_is_walked` | fails at the assertion | **passes** |
| 1498, 1688, 1739, 1759, 1781, 1803 suites | pass | **pass, each alone** |

**What is left of the word, and why it is a different defect.** One subtest:
`event-listener-not-fully-active-navigated.html` — a document its iframe has
navigated away from is no longer fully active either, and
`document_is_detached_frame` only knows a frame that *left the tree*. It wants
the navigation to mark the document it replaced, which is a fact about the
frame's history rather than about the dispatch. The same file's nested-parent
subtest passed in one run of this phase and failed in another: it is listed, and
the flake is in the navigation, not in this change.

Phase [1816](../phases/1816-a-dispatch-is-re-judged-as-it-is-walked.md) closes
this much of it.
