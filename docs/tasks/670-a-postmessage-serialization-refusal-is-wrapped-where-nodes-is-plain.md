# A postMessage serialization refusal is wrapped where Node's is plain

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