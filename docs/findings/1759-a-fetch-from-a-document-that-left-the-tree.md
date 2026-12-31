# Finding 1759: The browser refuses a fetch twice over, and this engine refused neither

Phase 1739 measured ten kinds of work started in a frame that is then removed
and left one difference on the table: a `fetch()` started in the frame before
it was removed **resolved** here and **rejected** in Chromium 158.0.0. This is
that difference, measured properly — three requests, one page, both engines.

| question | Chromium 158.0.0 | engine before | engine after |
| :--- | :--- | :--- | :--- |
| `fetch()` started, then the frame removed, answer awaited | rejected, `TypeError: Failed to fetch` | **resolved 200 "hello"** | rejected, `TypeError: Failed to fetch` |
| `fetch()` called from the retained realm *after* the removal | rejected, `TypeError: Failed to execute 'fetch' on 'Window': The global scope is shutting down.` | **resolved 200 "again"** | rejected, `TypeError: Failed to execute 'fetch' on 'Window': this document is not fully active` |
| `new XMLHttpRequest()` + `send()` from the retained realm | threw `TypeError` at `new XMLHttpRequest()` | **loaded 200** | still loads — untouched, see below |

**Why the browser refuses, and why that answer is not simply "the context is
gone".** Blink's words say it: *the global scope is shutting down*. Removing an
`<iframe>` destroys its browsing context and its global object, so a request
made from it has no client left to be answered, and a new one cannot be made at
all. This engine does not destroy the realm — Phase 1182 keeps it standing so a
script holding one of its objects is not torn out from under it — so neither
refusal came for free, and each had to be written.

**What the fix is.** The request context carries one more question,
`document_still_active`, which the interpreter answers from its own realm and
document; `fetch()` asks it three times — when it is called, before the request
goes out, and again before the answer is handed to the page. The last two are
what make the in-flight case the browser's: a frame can leave the tree while a
request it made is on the wire, and its answer must not arrive.

**Two places where the words differ, and why that is honest.** Chromium's
"shutting down" is true of Chromium and not of this engine, whose realm is
retained on purpose; saying it back would be a lie in the engine's own voice.
The *shape* is the same — a rejected promise, a `TypeError`, and no resolution
after the document has gone — and the message says what this engine's
predicate asks: *this document is not fully active*. The first case's words are
identical to the browser's because that rejection is the browser's network
error, which this engine already spells the same way.

**What it did not make.** `XMLHttpRequest` from a retained realm still loads,
where Chromium throws in the constructor; `fetch()` was the question, XHR is a
second interface with its own construction path, and it stays open in the task
file. Nothing in the WPT ledger moved — the vendored `fetch/api/response`
family is 96 of 96 both ways, and a whole `make wpt` is 20,315 of 20,837 with
522 listed and 0 unlisted. The suite
`tests/suites/1759-a-fetch-from-a-document-that-left-the-tree.cpp` holds the
three answers and two controls, and fails on all of the assertions above
against the tree before the change.

Phase [1759](../phases/1759-a-fetch-from-a-document-that-left-the-tree-is-refused.md)
closes it.
