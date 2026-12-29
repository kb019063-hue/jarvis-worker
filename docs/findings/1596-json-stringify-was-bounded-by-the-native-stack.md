# Finding 1596 — JSON.stringify was bounded by the native stack

**Severity:** conformance. A page that serializes a structure nested
past some twelve thousand levels — generated data, a deep tree from
the network — gets `RangeError: Value is nested too deeply to
serialise` here where Chromium 158 writes the text, on the same page
whose `JSON.parse` already takes a million levels.

Phase 1573 put both JSON readers on frame vectors and left the writer
named as the remainder. Measured on the claim base (`786f5e22`):
10,000 nested arrays write 20,001 characters; 12,361 levels is the
deepest that writes; 100,000 and 1,000,000 refuse. Chromium 158
writes the first (200,001 characters with the nest's leaf digit) and
the second (2,000,001), and the readers take the million here too.
Node v22.22.3 refuses earlier than this engine did — its writer
recurses as well — but the row's measure is the browser's, as Phase
1573 set it for the readers. The cause was one recursion:
`JsonWriter::write_value` walked the value on the C++ stack and
refused at `stack_is_exhausted()`, with a linear-scan circular check
and a per-level copied indent string beside it, both quadratic at
depth.

Phase 1596 rewrites the writer as the readers' shape: an explicit
frame stack driven by one loop, each node's head (`toJSON`, replacer,
raw JSON, wrappers, the BigInt refusal) asked in the walk's own order
before anything is written for it, circular detection against a hash
set of the open ancestors, indentation from a depth count. Evidence:
suite 1573's new writer lines (a million levels, objects, both
replacers at depth, indented arithmetic, a deep circle's `TypeError`,
a round trip), a 64-answer differential battery identical to the base
but the one deep-circle answer the guard used to pre-empt, and
`make test` at 1363 suites + 114 cross-origin checks. The reviver
walk's recursion is Phase 1573's settled browser parity, unchanged.
