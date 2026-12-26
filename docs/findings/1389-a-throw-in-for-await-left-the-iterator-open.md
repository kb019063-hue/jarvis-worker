# Finding 1389: a throw in `for await` left the iterator open

Found by the first run of web-platform-tests' `streams/`, while adding the
Streams API. Measured on `16932b77f`, against Node v22.22.3:

```js
const it = { [Symbol.asyncIterator]() { return {
    next() { return Promise.resolve({ value: 1, done: false }) },
    return() { console.log('closed'); return Promise.resolve({}) } } } };
for await (const x of it) break;       // closed
for await (const x of it) throw 1;     // nothing; Node: closed
```

A loop over a stream that throws therefore left the stream locked and its source
running, with no error said. `for...of` was right: it goes through
`js_iterate`, which closes on every way out. The async loop was a second copy of
that loop in `JsInterpreter::exec_for_in_of`, and it closed on `break` and
`return` only. The same copy also did not close on `return()` of the generator
around it, took a `return` that answered a number for an answer, and kept its
iterator where a collection does not look.

It now closes through `close_async_iterator` (ECMA-262 §7.4.13), which was
already there for `Array.fromAsync`. The exception is caught, the handler left,
and the iterator closed after it: closing waits, and a frame must not be parked
inside a `catch`.

What was missing altogether, and is why this was not seen before: the engine had
no `ReadableStream`, `WritableStream` or `TransformStream`, so
`(await fetch(u)).body.getReader()` was a `TypeError`, and `Response` had no
`bodyUsed` and let its body be read any number of times.
