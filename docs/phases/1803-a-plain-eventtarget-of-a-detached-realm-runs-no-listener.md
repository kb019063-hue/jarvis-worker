# Phase 1803: A plain EventTarget of a detached realm runs no listener

**What was wrong.** Phase 1498 skipped the listeners of a detached frame's
element, document and window, and its finding said what it had not measured: *a
plain `EventTarget` of the detached realm, and click activation on the retained
tree*. Measured against Chromium 158.0.0, the browser's rule is wider than
nodes: every target of that realm runs nothing, and it is the **target's**
realm that decides, not the realm the listener function was made in — a listener
the page wrote and attached to the frame's `EventTarget` does not run either.
This engine ran all of them: a `new EventTarget()` of the frame, an
`AbortSignal` of the frame, and a page-made listener on both.

**The mend.** One change, in the dispatch's test for a detached target
(`src/js/DomEventBindings.cpp`). It already asked whether a node's document, or
the target being *the* window of a detached realm. Now, for any other object
target, it finds the realm by walking the object's prototype chain to a realm's
own `EventTarget.prototype`:

```cpp
if (!owner->has_proto("EventTarget")) continue;
JsObject* event_target_proto = owner->proto("EventTarget");
for (JsObject* at = target.object_val->prototype; at; at = at->prototype) {
    if (at == event_target_proto) { detached_target = true; break; }
}
```

The event's path is still built and its `target` still reads as on any
dispatch; only the invocation is skipped, as for a node.

**Measured.**

| question, from the page after the frame went | Chromium 158.0.0 | before | after |
| :--- | :--- | :--- | :--- |
| `target.dispatchEvent(new Event('ping'))`, listener made in the frame | accepted, no listener | ran | **accepted, no listener** |
| the same, listener made in the page | accepted, no listener | ran | **no listener** |
| `controller.abort()` on the frame's `AbortSignal` | accepted, no listener | ran | **no listener** |
| the page's own target; a frame that stays | listener runs | runs | **runs** |

| | before | after |
| :--- | :--- | :--- |
| `make test`, suite `a_plain_eventtarget_of_a_detached_realm_runs_no_listener` | fails at the assertion | **passes** |
| `make wpt` | 20,328 / 20,856, 530 listed | **20,336 / 20,856, 520 listed, 0 unlisted** |
| `dom/events` `not-fully-active-listeners` | 12 subtests | **4** |
| `WPT_FLOOR` | 20,328 | **20,336** |
| `tests/wpt/README.md` | `not-fully-active-listeners` 12 | **4**, with what the remaining four want |

The eight subtests the browser's rule un-lists are named in
[finding 1803](../findings/1803-a-plain-eventtarget-of-a-detached-realm.md);
they are the vendored suite's own test of this rule, which had been listed as a
defect since the family was vendored.

**What it did not make.** The four subtests still listed want the rule *inside*
a dispatch already running — a node adopted into a removed iframe's document
mid-dispatch, a document its iframe navigated away from, and the two files that
remove the iframe during the capture phase or from within a listener. Click
activation on the retained tree is still unmeasured. The canvas
context-loss, the interface-object hiding and the 32-realm cap of row 1111 are
untouched, and `AbortSignal.any()` is still #1681's.

**A note on the sandbox.** The full local `make test` here is subject to the
rotating worker-startup flake and to timing suites failing under load (Phases
1620/1647/1666/1688/1739/1759/1781); CI's `Build & unit tests` is where the
whole run is judged.
