# Finding 1690b — the event a request fired had no target

`call_handler` is how IndexedDB's objects fire events: it reads the object's
`on<type>` slot and calls it with a fresh `Event`. What it did not do was
*dispatch* the event at that object, so `event.target` — a getter on
`Event.prototype` reading the dispatch state — answered `null`.

The idiom every IndexedDB sample is written with is `e.target.result`:

```js
var request = store.get('a');
request.onsuccess = function (e) { console.log(e.target.result); };
```

which is not a style choice: the handler is called with the request as its
`this` *and* the event, and a handler shared between two requests must read the
one that answered it. In the engine that page threw
`TypeError: Cannot read properties of null (reading 'result')` — and because a
handler runs under `js_call_guarded`, it did so silently: the transaction went on
and the page simply never saw its answer.

The engine already had the two calls for this — `begin_event_dispatch_at_target`
and `end_event_dispatch_at_target`, which set `target`, `currentTarget` and
`AT_TARGET` for an object that is not in a tree — and seven other bindings use
them. `call_handler` now does too, which fixes `target` on `success`, `error`,
`complete`, `abort` and `upgradeneeded` in one place; `preventDefault()` on an
`error` event, which cancels the abort, went through the same path and still
does (`indexeddb_step_3_abort_and_what_it_puts_back` covers it).

Found while writing the lifetime's test, which needed `e.target.result` to read
an answer back and could not: the first probe of the lifetime died on the `null`
before it reached the thing it was measuring.
