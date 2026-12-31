# Finding 1781: The XHR of a dead document kept sending, and its answers kept arriving

Phase 1759 answered the `fetch()` question and left one interface standing:
`XMLHttpRequest` from the same retained realm. Measured properly, with a
request that is in flight when the frame goes, one that is opened before and
sent after, and one made afterwards, Chromium 158.0.0 and this engine differed
on **every line** — and after this phase they differ on none of them:

| question | Chromium 158.0.0 | engine before | engine after |
| :--- | :--- | :--- | :--- |
| `send()` from a document that has left the tree | `NetworkError: Failed to execute 'send' on 'XMLHttpRequest': Failed to load '<url>': Document is already detached.` | **sent, loaded 200** | the browser's words, exactly |
| the object after that throw | `readyState` 4 | — | 4 |
| a request in flight when the frame went | no `load`, no `error`, no `readystatechange`; `readyState` 1, `status` 0 | **fired `load` 200 with the body** | nothing fired; `readyState` 1, `status` 0 |

Two controls held the frame to it: an XHR in the page and an XHR in a frame
that stays both load 200 with their bodies, before and after.

**Why the words are the browser's here and not in Phase 1759.** There the
browser said the global scope was *shutting down*, which is Chromium's teardown
and false of a realm this engine keeps standing, so the message was this
engine's own. *"Document is already detached"* is true of this engine word for
word: the document is detached, and Phase 1498's predicate is exactly the
question. A page that reads the message gets the same sentence from both.

**What the two guards are.** In `send`, before anything is performed: the
document is asked whether it is detached, the object is put in DONE, and the
`NetworkError` is thrown — the state first, because Chromium's caller sees
`readyState` 4 after the catch. In `deliver`, the posted task that would read
the response and fire `readystatechange`/`progress`/`load`: a detached document
returns before any of it, and the state is left alone, because Chromium leaves
it at OPENED — the request is neither finished nor answered, it simply never
arrives.

**What it did not make.** Nothing in the WPT ledger moved: `make wpt` is
20,326 of 20,856 with 530 listed and 0 unlisted, and the `fetch/api/response`
family that drives XHR keeps its 96 of 96. The fetch message difference Phase 1759
recorded is unchanged and still recorded there. And the rest of
[the task file](../tasks/1739-a-detached-document-delivers-nothing.md) is
untouched: the plain `EventTarget` of a detached realm, the canvas
context-loss, the interface-object hiding, the 32-realm cap, and
`AbortSignal.any()` (row 1616, #1681's).

Phase [1781](../phases/1781-an-xmlhttprequest-of-a-document-that-left-the-tree-sends-nothing.md)
closes it.
