# A buffer under two names

`SharedArrayBuffer` is the one built-in that is not a new thing but a second
name for one the engine already had. `ArrayBufferData` is a length, a maximum
length, four flags and a `std::vector<uint8_t>`; views over it hold a
`shared_ptr` and never ask which constructor made it. Nothing in that state is
about the constructor at all — the `immutable` flag from the Stage 2.7 proposal
had already taught the engine that a flag can change what a door does without
changing what is behind it — so the only piece of `ArrayBuffer` that was really
`ArrayBuffer`'s was the prototype `allocate_buffer_object` handed out.

That is why the count of failing tests was misleading. 219 tests of
`built-ins` failed over this, and not one of them failed for a step the engine
had got wrong: they failed at `SharedArrayBuffer is not defined`, or at the
first view they tried to make over one. A directory's failures read as a
backlog of behaviour until the cause is looked at, and this one was a missing
noun.

The half that was *not* free is the half the proposal exists for. Every method
of `ArrayBuffer.prototype` had been written when the only buffer there was, and
each of them took `buffer_of` — which, once there were two kinds, would have
happily resized a shared buffer, detached it, and transferred it into an
immutable one. §25.1 says otherwise for each of them, and the tests say it
too: `ArrayBuffer.prototype.detached` on a `SharedArrayBuffer` is a TypeError,
not `false`. Adding the second type meant narrowing the first one's brand in
eleven places, and the suite proves each of the eleven from the other side, the
way `SharedArrayBuffer/prototype/growable/this-is-arraybuffer.js` does with an
accessor carried onto an `ArrayBuffer` and read there.

The three lines a page will notice are the ones where the standard made a
choice this engine would not have:

```js
new SharedArrayBuffer(1.5).byteLength        // 1 — ToIndex truncates
sab.grow(n)                                  // up only; a shared buffer cannot shrink
sab.slice()                                  // species, and the answer must be shared too
```

`grow` is the one place a shared buffer differs from a resizable one in
behaviour rather than in brand: `ArrayBuffer.prototype.resize` may shrink,
`SharedArrayBuffer.prototype.grow` may not, because the memory a second agent
is reading cannot be given back to the allocator under it. This engine has one
thread today, so nothing here can observe that — but the rule is the standard's
and the day Workers are real, the rule is already the shape the code has.

What remains is the other half of the noun: `Atomics`, which is 389 tests and
the reason a page looks for a shared buffer in the first place, and a clone
that keeps the type it copied. Both are rows now. The type itself is complete
enough that the tests for it all pass, which for a built-in is the only
definition of complete that matters.
