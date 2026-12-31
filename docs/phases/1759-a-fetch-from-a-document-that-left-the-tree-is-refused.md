# Phase 1759: A fetch from a document that left the tree is refused, as the browser refuses it

**What was wrong.** Phase 1739's probe left one difference standing: a
`fetch()` started in a frame that is then removed resolved here with its body
and rejects in Chromium 158.0.0. Measured again, on three requests, the browser
refuses twice — the request in flight when the frame goes rejects with
`TypeError: Failed to fetch`, and a request started from the retained realm
afterwards rejects with *"The global scope is shutting down."* — and this
engine refused neither: both resolved, and so did a `XMLHttpRequest` from the
same place.

**The mend.** The request context carries a question the host answers,
`document_still_active` — filled in by the interpreter from its own realm and
document, and empty for a worker's request, which has no document and is
therefore never refused:

```cpp
// include/litebird/net/ResourceLoader.hpp, in ResourceRequestContext
std::function<bool()> document_still_active;

// src/js/JsInterpreter.cpp, where the context is read for a call
context.document_still_active = [alive, realm, document]() -> bool {
    if (!alive->load(std::memory_order_relaxed)) return false;
    if (!realm) return false;
    if (!dom::realm_of(*realm).alive) return false;
    return !dom::document_is_detached_frame(*document);
};
```

`FetchAPI::fetch` asks it when it is called (a `TypeError` promise rejection
saying the document is not fully active), before the request goes out, and
again after the loader answers and before the response is resolved, where the
rejection is the browser's network error — `TypeError: Failed to fetch`. The
third ask is the one that matters: the frame can leave the tree while a request
it made is on the wire.

**Measured.**

| | Chromium 158.0.0 | before | after |
| :--- | :--- | :--- | :--- |
| in flight when the frame goes | `TypeError: Failed to fetch` | resolved 200 | **`TypeError: Failed to fetch`** |
| started after the frame went | rejected, `… The global scope is shutting down.` | resolved 200 | **rejected, `… this document is not fully active`** |
| the page's own fetch | resolves | resolves | **resolves** |
| a frame that stays | resolves | resolves | **resolves** |

| | before | after |
| :--- | :--- | :--- |
| `make test`, suite `a_fetch_from_a_document_that_left_the_tree_is_refused` | fails on every line of the assertion | **passes** |
| `run_wpt.py --filter fetch` | 96 / 96 | **96 / 96** |
| `make wpt` | 20,314 / 20,837, 523 listed | **20,315 / 20,837, 522 listed, 0 unlisted** |
| `docs/metrics.json`, `WPT_FLOOR`, `README.md` | — | **not touched** |

The one moving subtest is not this phase's: `WPT_FLOOR` is 20,314 on `main` and
the same tree reads 20,315 both before and after the change, with no listed row
passing and nothing unlisted — the floor is a minimum that `make wpt` still
clears, and a phase that touched no `dom/*` family leaves the ledger to the
phase that does.

**The words, and why they are not Chromium's.** *"The global scope is shutting
down"* is true of Chromium, which discards the frame's context, and false here:
this engine keeps the realm standing (Phase 1182) so that a script holding one
of its objects is not torn out from under it. The shape is the browser's — a
rejected `TypeError`, and no resolution once the document has gone — and the
message names this engine's own predicate.

**What it did not make.** `XMLHttpRequest` from a retained realm still loads
where Chromium throws in the constructor — a second interface with its own
construction path, listed open in
[the task file](../tasks/1739-a-detached-document-delivers-nothing.md) — and
the rest of that file's list is untouched: the plain `EventTarget` of a
detached realm, the canvas context-loss, the interface-object hiding, the
32-realm cap, and the `AbortSignal.any()` half of row 1616.

**A note on the sandbox.** The full local `make test` here is subject to the
rotating worker-startup flake (Phases 1620/1647/1666/1688/1739), and a run
under load fails timing suites too: this branch's full run stopped in
`906-getcomputedstyle-with-many-container-rules`, whose own control read
2.13 ms and whose 32 calls then took 222 ms of a 200 ms budget, and which passes
alone at 14 ms of 1,700. CI's `Build & unit tests` is where the whole run is
judged.
