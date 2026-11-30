# Finding 643 — an operation that fails takes nothing

Phase 643. Status: **fixed.**

## 1. The twin that had to wait its turn

Finding 640's ordering rule — validate the list, serialize, detach only when
the packet is whole — was applied to the message path in #640 while
`structuredClone`'s own file was another claim's. The defect this leaves on
main is the exact twin: `structuredClone(Symbol(), { transfer: [ab] })`
threw and still detached `ab`. A caller that catches the error has no way to
know its buffer went with it, and the list it passed is the only thing it
lost — the operation's whole point was to move something, and it moved
without succeeding. Node v22.22.3's answer is the discipline: `byteLength`
4, contents intact, nothing moved until everything succeeded.

## 2. The side effect corrupted the error message too

With detach-as-you-validate, a duplicate entry `[d, d]` detached `d` on the
first iteration and reached the duplicate check with a dead buffer — whose
kind test then failed, so the error said "a transferable that is not an
ArrayBuffer" about a buffer the caller had just listed twice. The wrongness
compounded: the side effect changed which error the caller saw. Validating
the whole list before any transfer gives each refusal its true name, and the
kind/liveness split (finding 640's second lesson) is what makes "a detached
ArrayBuffer" reachable at all.

## 3. What the identity map was for

The old `transferred` map answered "the clone of a listed buffer is the
buffer it was transferred to, not a copy" — meaningful only when the buffer
was already moved before the writer reached it. With detach-after, the
writer meets a live buffer and copies its bytes, and the clone is the same
new buffer with the same bytes either way; the map was scaffolding for the
wrong order, and the ordinary `seen` map answers the one real question (the
same buffer reachable twice clones once).
