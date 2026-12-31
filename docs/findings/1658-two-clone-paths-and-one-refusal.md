# Finding 1658: The two clone paths disagreed about nothing until a module arrived

`structuredClone(module)` and `postMessage(module)` are the same algorithm in
the standard — "StructuredSerialize" then a clone — but this engine has two
implementations of it: an in-memory walk in `BuiltinsObject.cpp` used by
`structuredClone`, and a packet in `JsOps.cpp` used by messages, `MessageChannel`
and `IndexedDB`. Each had its own list of what is allowed. Neither allowed a
`WebAssembly.Module`, so the defect was consistent, and the fix had to be made
twice.

Two things worth keeping:

- **A refusal written in a list of kinds is invisible.** Both paths said "a
  host object" and both were right by their own list. The standard's list is
  the one that mattered, and it says `Module` is `[Serializable]`. A comment on
  the refusal that names the standard's step (js-api §5.1) would have made the
  omission findable by reading, not by posting a module at a worker.
- **The two paths must be changed together, or a page gets a different answer
  depending on which door it used.** They are now; the suite posts through both
  (`structuredClone`, then a `Worker`) rather than trusting that one fix covers
  the other.

Cost of not having done it earlier: a page that compiles a module and hands it
to a worker had to send the bytes and recompile them there — the exact work
that serializing compiled code exists to avoid.

Phase [1658](../phases/1658-a-webassembly-module-crosses-a-realm.md) is the fix.
