# Finding 1646 — zipKeyed left its iterators open

**Severity:** conformance. A page that calls `Iterator.zipKeyed` over
an object whose property descriptors cannot be read quietly — a Proxy
whose `getOwnPropertyDescriptor` trap throws on some later key —
leaks every iterator the call had already opened: their `return`
methods never run, so whatever those iterators hold (generators'
`finally` blocks, file handles, subscriptions) is never cleaned up,
while the caller sees the trap's error as if nothing were owed.

Measured on the claim base (`6a524ddb`): `Iterator.zipKeyed` over a
Proxy of `{first, second, third}` whose trap throws `RangeError` on
`"third"` throws that RangeError with an empty close log. The
standard (§27.1.2 step 12, IfAbruptCloseIterators on the
`[[GetOwnProperty]]` step) closes the opened iterators in reverse
order — `second`, then `first` — swallowing a close failure against
the pending throw (IteratorClose §7.4.11 step 5), then rethrows the
original. The pinned test262 file for exactly this fails on the log.
The cause was local: the eager-opening loop guarded the value read
and the iterator opening with close-on-abrupt, but the enumerability
re-examination between them — the property-table peek that step 12
performs as `[[GetOwnProperty]]` — stood outside the guard, so its
abrupt completions (a Proxy trap is run by the peek's exotic path)
escaped unclosed. Phase 1646 wraps that one check in the same guard:
close the opened iterators backwards with the throw pending, rethrow
the original. Evidence: the corpus file passes (zipKeyed + zip
82/82, the Iterator directory 684/684, differential +1/−0 against
the base), and suite 1646 pins the order, the swallowed close
failure and the error's identity, red on the base. Node v22.22.3 has
no `Iterator.zipKeyed` (`typeof` is `"undefined"`), so the corpus
assertion and the standard's step are the whole measure.
