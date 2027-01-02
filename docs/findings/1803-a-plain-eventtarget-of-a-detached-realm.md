# Finding 1803: The rule reached nodes and windows, and stopped at every other target

Phase 1498 stopped the listeners of a detached frame's element, document and
window, and wrote down what it had not measured: *a plain `EventTarget` of the
detached realm, and click activation on the retained tree*. This is the first of
those, measured, and the browser says the same thing about every target of that
realm — not only the ones with a node behind them.

| question, asked from the page after the frame was removed | Chromium 158.0.0 | engine before | engine after |
| :--- | :--- | :--- | :--- |
| `target.dispatchEvent(new Event('ping'))` on the frame's own `EventTarget`, listener made **in the frame** | accepted, **no listener** | accepted, listener ran | **accepted, no listener** |
| the same target, listener made **in the page** | accepted, **no listener** | listener ran | **no listener** |
| `controller.abort()` on an `AbortSignal` of that realm | accepted, **no listener** | listener ran | **no listener** |
| the page's own `EventTarget` | listener runs | runs | runs |
| a frame that stays in the tree | listener runs | runs | runs |

The second line is the interesting one: the browser runs neither listener, so
what it judges is **the target's realm**, not the realm the listener function
happened to be made in.

**Why the engine had to be told.** Its realm is retained on purpose (Phase
1182), and Phase 1498's test asks a *node* or a *window* whether it is a
detached frame's. An `EventTarget` made by `new EventTarget()`, an
`AbortSignal`, a `MessagePort` — nothing of those has a node behind it, so the
dispatch never asked the question. Now the dispatch finds the realm of any
object target by walking its prototype chain to a realm's own
`EventTarget.prototype`, and skips the invocation when that realm's document has
left the window's tree. The path is still built and the event's `target` still
reads as on any dispatch, so "dispatch still happens, only the listeners are
skipped" — which is a subtest of the vendored suite, named exactly that.

**The vendored suite had the answer all along.** Eight subtests of
`dom/events` were listed as failing for this rule and pass the moment it is
made:

- `event-listener-not-fully-active-target.html` — "EventTarget created in a
  removed iframe", "with an event from that iframe", "with a listener added
  after removal", "Dispatch still happens … only the listeners are skipped",
  "handleEvent is not looked up", "Abort listeners on an AbortSignal from a
  removed iframe do not run";
- `event-listener-not-fully-active-navigated.html` — a nested iframe whose
  parent document is no longer fully active, and one whose parent iframe was
  removed.

`make wpt` 20,328 → **20,336 of 20,856**, listed **530 → 520**, `WPT_FLOOR`
20,328 → 20,336, `tests/wpt/README.md`'s `not-fully-active-listeners` **12 → 4**.

**What is left of that word, and why it is not the same defect.** The four
remaining subtests want the rule *inside a dispatch already running*: a node
adopted into a removed iframe's document mid-dispatch, a document its iframe
navigated away from, and the two files that remove the iframe during the capture
phase or from within a listener. Each needs the path to be re-judged as it is
walked, not only at the start, and none of them is claimed here.

**What it did not make.** Click activation on the retained tree is still
unmeasured (Phase 1498's other half); the canvas context-loss, the
interface-object hiding and the 32-realm cap of row 1111 are untouched; and
`AbortSignal.any()` is still #1681's.

Phase [1803](../phases/1803-a-plain-eventtarget-of-a-detached-realm-runs-no-listener.md)
closes this much of it.
