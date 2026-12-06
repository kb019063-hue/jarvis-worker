# Finding 855 — the third namespace had no name

Status: **closed by Phase 855**. `Reflect` carried no own `Symbol.toStringTag`,
so `Object.prototype.toString.call(Reflect)` answered `[object Object]` — the
answer an ordinary object gives — and `built-ins/Reflect/Symbol.toStringTag.js`
failed. Its `Math` and `JSON` siblings passed.

## The shape of it

ECMAScript gives exactly five namespace objects an own `@@toStringTag`:
`Math` (§21.3.3), `JSON` (§25.6.4), `Reflect` (§28.1.14), `Atomics` (§25.4.14)
and `Intl` (§8.1). This engine implements the first three, and had given the tag
to two of them. `Atomics`, `Intl` and `WebAssembly` are absent entirely, so
**`Reflect` was the whole of the gap** — and a one-line gap in an engine that
otherwise does this rule correctly is easy to read past, because the two
siblings that pass are the evidence that the rule is known.

What makes it a finding rather than a typo is what it looked like from outside.
§20.1.3.6 asks for the tag **before** the built-in brand, so an object with no
tag is not "unnamed"; it reports itself as `[object Object]`, which is to say it
claims to be exactly the thing a namespace object is not. A missing property
presented as a confidently wrong answer.

## The measurement, and one that had to be thrown away

```
default directories   15,444 -> 15,445    gained 1, lost 0
whole suite           37,990 -> 37,991    gained 1, lost 0
```

Both pairs come from **one run of one command against two binaries on the same
tree** — `--binary before=… --binary now=…`, the `before` built by removing this
phase's one line and rebuilding — and were taken after `main` was merged in.

The first attempt read a single-binary figure (37,959) against the ledger's
stored 37,923 and would have reported a gain of 36; that figure was from
4 December and 35 behind the branch. Before the merge was done the pair was
37,958 -> 37,959, and by the time `main` was merged `main` itself was at 37,990,
so the pair was measured a third time on the merged tree. **A stored number is
not a baseline, and neither is an earlier pair once the tree under it has
moved.** One line changing by one test is exactly the case where a stale
baseline produces a plausible, wrong, larger number.

The `Atomics`, `Intl` and `WebAssembly` namespaces do not exist here, so their
absence is not a gap this phase could close; what is left of the namespace
question is those objects, and they are their own tasks.

## A row whose open items were already closed

While measuring, two items in the `Object-produced Symbol property keys` row's
note turned out to be stale: `Symbol.prototype[Symbol.toPrimitive]` exists and is
a function (Phase 570), and a well-known symbol used as a property key survives
as a symbol through `getOwnPropertySymbols` and back through lookup (Phase 538
itself). Probed, not assumed. Neither is this phase's work; both are recorded
here so the next reader of that row checks rather than believes.
