# A primitive postMessage transfer list is refused in Node's words

**Done in Phase 813** ([phase](../phases/813-primitive-transfer-list-is-node-sentence.md),
[finding](../findings/813-the-iterator-said-what-the-sentence-should.md)): a
`MessagePort`, a `Worker`, and a worker's own `postMessage` refuse a transfer
argument that is a number, a boolean, a string, a symbol or a BigInt with a
`TypeError` whose sentence is Node v22.22.3's: `Optional transferList argument
must be an iterable`. It was `5 is not iterable`, and for `'ab'` a
`DataCloneError`.

## Files

`src/js/DomWindowBindings.cpp` (`message_port_transfer_list`),
`src/js/Worker.cpp` (`worker_transfer_list`),
`tests/suites/813-primitive-transfer-list-is-node-sentence.cpp`

## Described in

Node v22.22.3 (measured: `MessageChannel` port, `Worker`), Phase 691 section 5

## Note

The window's `postMessage` shares the helper and is not changed: Node has no
window to measure it against.
