# Finding 635: missing array places became undefined in a message

The worker/window/MessagePort packet stored the dense vector as values,
claiming a hole and `undefined` were the same. They are observably different:
`0 in array` and `Object.keys` see only the latter. It also lost logical array
length beyond that vector. Phase 635 records array length and serializes own
enumerable properties instead; its tests, Node comparison and same-agent
follow-up are in `docs/phases/635-message-clone-array-holes.md`.
