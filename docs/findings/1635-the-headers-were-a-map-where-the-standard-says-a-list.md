# The headers were a map where the standard says a list

**Finding 1635** — the Headers object was a `std::unordered_map` of name to
joined value, and every one of the family's failures follows from that one
choice.

## What I expected

That vendoring `fetch/api/headers` would find one or two validation gaps. The
engine already had guards (request, request-no-cors), the forbidden-name list,
CORS-safelisted values and the `x-http-method-override` rule, and the
`headers-forbidden-override` file answers 90 of 90 on the old code.

## What it was

Four things, in the order the tests found them:

**A map cannot hold `set-cookie`.** The standard's header list keeps one entry
per append, and `set-cookie` is the name iteration does *not* combine. With one
string per name, `getSetCookie()` has nothing to read, and the old code's answer
was to drop the name entirely — so a page could not see a cookie a server sent.
The list also makes `to_map()` a view rather than the storage, which is why the
cache and worker paths changed three lines each instead of being rewritten.

**The iterator is not a snapshot.** Its pairs are a sort-and-combine of the
*live* list recomputed on every step, with a counter that only goes up. That
sounds like an implementation detail until the tests name three shapes it makes:
a header removed before its turn is skipped, one removed after its turn makes
the next pair slip past, and one appended before the counter is reached is
walked **twice** (`bar, baz, baz, foo, quux`). Node answers all four mutation
rows exactly as the tests ask. A snapshot would pass none of them, and the
engine's `keys()` returned an array.

**The iterator's `next` belongs to a prototype with a shape.** The tests read
`Object.getPrototypeOf(Object.getPrototypeOf(headers.keys()))` and require the
`next` descriptor to be enumerable — the engine's own iterator prototypes keep
it hidden, so this one is built with the flag set, and says so in a comment.

**Validation is done after normalisation, not before.** `append("x-http-method",
"\rtrace")` must not throw: the value trims to `trace`, which is then a
forbidden method for that name and is dropped. The engine validated first and
threw "Invalid header value", which is this phase's most surprising diff —
because the old behaviour looked more careful.

Two smaller ones came with them: a value is *bytes*, so a `U+00A0` in a value
came back as the replacement character under a UTF-8 assumption, and the record
conversion's order is visible to a Proxy — `[[OwnPropertyKeys]]`, then per key
`[[GetOwnProperty]]`, then `[[Get]]`, which `headers-record.any.js` logs trap by
trap, all 13 subtests of it.

## What the probes were worth

- Node v22.22.3's `Headers` passes the family's own tests, so it is the oracle
  for the object's core and the suite records 31 of its answers. It is **not**
  the oracle for guards: undici applies none, keeping `cookie` and
  `x-http-method-override: trace` on a Request and `set-cookie` on a Response.
  Recording that would have pinned a wrong expectation, so the guards are
  measured by the vendored tests, which the engine answers 90 of 90 and 24 of
  24.
- The leak check in the Streams suite (`streams that are over leave no cell`)
  caught the first draft: a `forEach` closure captured the object it was a
  property of, which is a cycle the collector cannot see. It now reads `this`.
- The proto map is keyed by an intrinsics address and holds raw pointers; the
  first draft registered the iterator prototype only when the slot was empty,
  so a torn-down realm's pointer survived and a later suite segfaulted. It is
  registered over whatever is there, per realm, and rooted through the
  constructor's captured payload.

## What is still open

- An HTTP server and `XMLHttpRequest` for the 64 listed rows.
- `Headers` methods on a prototype rather than the instance.
