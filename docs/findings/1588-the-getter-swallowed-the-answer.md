# Finding 1588 — the prototype's getter swallowed the own property that held the answer

The first draft of `IDBRequest` put `result`, `error`, `readyState`, `source`
and `transaction` where the standard puts them, as accessors on
`IDBRequest.prototype`, and the task that answered a request set them on the
request itself with `JsValue::set_property`. Every request answered
`undefined`:

```
upgrade 0->1
created items keyPath=id
opened shop v1 stores=["items"]
put key=undefined          <- the key it had just stored as 1
get undefined
count undefined
```

`set_property` is an ordinary assignment — `[[Set]]` — and §10.1.9.2 sends it up
the prototype chain. It finds an accessor named `result` there, that accessor
has no setter, and the assignment does nothing at all. Nothing throws: in
sloppy code a write to an accessor with no setter is silently dropped, and this
binding is not strict code. So the store did its work, the clone read back
correctly (a debug print of the packet showed one `Number` node), the event
fired, and the page was handed `undefined` for a key that was in the table.

The fix is to stop pretending the two halves are separate: the request's five
fields are own data properties, set when the request is made and again when it
is answered, and there is no accessor on the prototype to swallow them. A page
reads `req.result` and gets the answer; `IDBRequest.prototype.result` is
`undefined` rather than a getter, which is the one observable difference from a
browser and is recorded in the row's file.

**What the engine would need to do it the standard's way**: an accessor on the
prototype whose getter reads a private slot on the receiver, and a task that
writes the slot rather than the property. That is an internal-slot mechanism for
DOM bindings, which this engine has for `Event` and for the canvas objects and
does not have for IndexedDB's requests yet.

Found in Phase 1588 while the first page was run by hand — the suite had not
been written, and its assertion of the whole log is what pinned the order of the
answers afterwards.
