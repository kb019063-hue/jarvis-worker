# Phase 1781: An XMLHttpRequest of a document that left the tree neither sends nor delivers

**What was wrong.** Phase 1759 answered the `fetch()` question of a document
removed from the window's tree and left `XMLHttpRequest` standing as an open
difference. Measured with three requests — one in flight when the frame goes,
one opened before and sent after, one made from the retained realm afterwards —
Chromium 158.0.0 and this engine differed on every line: the browser refuses
`send()` with a `NetworkError` naming the URL and the detachment, and delivers
nothing for a request already in flight, while this engine sent all three and
fired `load` with their bodies.

**The mend.** Two guards, both asking Phase 1498's predicate, in
`src/js/DomWindowBindings.cpp`:

```cpp
// in `send`, before anything is performed
if (r.document && document_is_detached_frame(*r.document)) {
    state.ready_state = 4;          // Chromium's caller sees DONE after the catch
    state.send_flag = false;
    throw_dom(r, "NetworkError",
              "Failed to execute 'send' on 'XMLHttpRequest': Failed to load '" +
                  state.url.href() + "': Document is already detached.");
}

// in `deliver`, the posted task that would read the response
if (r.document && document_is_detached_frame(*r.document)) return;
```

The second leaves the object alone rather than finishing it, because that is
what Chromium leaves: `readyState` 1 and `status` 0, no `readystatechange`, no
`progress`, no `load`, no `error` — the request never arrives and never ends.

**Measured.**

| | Chromium 158.0.0 | before | after |
| :--- | :--- | :--- | :--- |
| `send()` from a detached document | `NetworkError: … 'Document is already detached.'` | sent, `load` 200 | **the same words** |
| `readyState` after that throw | 4 | 1 | **4** |
| request in flight when the frame went | nothing fired; `readyState` 1, `status` 0 | `load` 200 with the body | **nothing fired; 1, 0** |
| an XHR in the page, and one in a frame that stays | `load` 200 with the body | same | **same** |

| | before | after |
| :--- | :--- | :--- |
| `make test`, suite `an_xmlhttprequest_of_a_document_that_left_the_tree_sends_nothing` | fails at the assertion | **passes** |
| `make wpt` | 20,326 / 20,856, 530 listed | **20,326 / 20,856, 530 listed, 0 unlisted** |
| `run_wpt.py --filter fetch` | 96 / 96 | **96 / 96** |
| `docs/metrics.json`, `WPT_FLOOR`, `README.md` | — | **not touched; `WPT_FLOOR` (20326) still reads the same** |

**Why the browser's words and not, as in Phase 1759, this engine's.** There the
browser said the global scope was *shutting down*, which is Chromium's teardown
and false of a realm this engine keeps standing (Phase 1182). *"Document is
already detached"* is true here word for word — the document is detached, and
`document_is_detached_frame` is the question — so a page that reads the message
gets one sentence from both engines.

**What it did not make.** No scoreboard moved, no ledger file changed, and the
rest of
[the task file](../tasks/1739-a-detached-document-delivers-nothing.md) is
untouched: the plain `EventTarget` of a detached realm, the canvas
context-loss, the interface-object hiding, the 32-realm cap, and the
`AbortSignal.any()` half of row 1616 (#1681's).

**A note on the sandbox.** The full local `make test` here is subject to the
rotating worker-startup flake and to timing suites failing under load (Phases
1620/1647/1666/1688/1739/1759); CI's `Build & unit tests` is where the whole run
is judged.
