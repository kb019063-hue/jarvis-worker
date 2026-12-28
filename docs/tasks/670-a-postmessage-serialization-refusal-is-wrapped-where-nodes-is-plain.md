# A postMessage serialization refusal is wrapped where Node's is plain — **done in Phase 691**

`postMessage`'s serialization refusal is wrapped — the engine answers
`Failed to execute 'postMessage' on 'MessagePort': Found invalid value in
transferList.` (and the same wrap for `Worker`) — where Node v22.22.3 answers
the serializer's errors as the plain `DataCloneError` string, unwrapped
(probed: `port.postMessage({}, [{}])`, `port.postMessage({}, [alive, dead])`
with dead detached, `port.postMessage({}, [ab, ab])` all answer the bare
string). The wrap is right for the DOM-level refusals — a bad target origin, a
closed port — which Node's browsers wrap the same way; it is wrong for the
three the serializer itself raises, which Node hands through bare.

Found while swapping the three reasons into Node's words in Phase 670
(`src/js/JsOps.cpp`, `clone_message_or_throw` and `throw_message_data_clone` in
`src/js/DomWindowBindings.cpp`): the reasons inside the wrap are now Node's
words, so what is left is the wrap around serialization refusals only. A fix
throws the serializer's `DataCloneError` plain and keeps the wrap for the
DOM-level refusals; the suite would grow two checks per sink (port and worker).

**Done in Phase 691** ([phase](../phases/691-postmessage-refusals-are-plain.md),
[finding](../findings/691-the-wrap-belonged-to-the-dom.md)): both exits —
`throw_message_data_clone` in `src/js/DomWindowBindings.cpp` and
`throw_data_clone_error` in `src/js/Worker.cpp` — are the plain
`throw_dom(…, "DataCloneError", reason)` that `structuredClone` already used,
and neither takes a `receiver`. A bad target origin keeps the Window wrap; a
closed port still takes nothing. The suite is
`tests/suites/691-postmessage-clone-refusals-are-plain.cpp` (14 page checks
plus a worker's two, read back through `onmessage`), and the one assertion
that had pinned the wrap, in `tests/suites/605-message-packets-carry-the-clone-
set.cpp`, now holds the bare sentence. Still open in this family: the
descriptions inside the sentences (row 84), and a non-iterable transfer list's
TypeError, which is Web IDL's sentence in Node and JS's here.