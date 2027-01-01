# Finding 1757: the snapshot visited keys the object no longer had

Finding 1757, from Phase 1757.

## What was wrong

Both for-in implementations collected the enumerable keys into a
list at loop entry and then visited the list. The list is the
spec's collection step, but the spec does not visit the list
blindly: its iterator asks `HasProperty(object, key)` when it
reaches each key and moves on if the answer is no. Without the
ask, a key deleted mid-loop — by the body, or by a nested loop over
the same object — was still visited, and the body read `undefined`
from a property that no longer existed anywhere in the chain.

## Where it came from

`EnumerateObjectProperties` reads as a snapshot: it walks the chain
and builds a list, and the walking is the visible work. The
per-step existence ask lives in the iterator the list is handed to
(%ForInIteratorPrototype%'s next), a different spec section from
the collection, so an implementation built from the collection
section alone — as both of these were, independently, in the
tree-walker and the VM — gets a loop that is Russian-doll correct
except for mutation during enumeration. The two implementations
agreed with each other (both visited the deleted key), which is
also why the bytecode differential oracle never flagged it:
agreement between two engines that share a reading of the spec
proves consistency, not conformance.

## Why it survived

Enumeration over a mutating object is the rare shape: ordinary
loops delete nothing, and the one pinned case that does (a nested
loop deleting the enumerated object's keys) sits in an ungraded
directory. The neighbouring mutations all behaved — re-adding a
deleted key visits it (the snapshot holds the name and the body
reads the live value), value changes show through, new keys are
correctly absent from the snapshot — so the loop looked live in
every way except the one the spec asks about explicitly: whether
the key is still there at all.
