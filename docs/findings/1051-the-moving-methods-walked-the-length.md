# The methods that move places walked the length

**Finding 1051.** Since Phase 288 an array's length is not its storage:
`[1, 2, 3]` with `length` a million holds three places and 999,997 holes. The
methods that move or copy places still ran the standard's loop over every index
below the length — `HasProperty`, then `Get` and `Set` or `Delete` — where the
answer was three places moved. `shift` took 153 ms at a million, 620 ms at four
million and 15.2 s at a hundred million; Node v22.22.3 takes 0, 3 and 8.4 s.

They now walk the places that are there, when nothing a loop can observe stands
in the way (no accessor on an index, no index on the prototype chain, no exotic
object or host hook in the chain) and the receiver's own storage is an eighth
of the length or less and the length is 16 or more. An iteration of the
standard's loop is visited only when the place it reads or the place it writes
is one of them; in between, the loop reads a place that is not there and deletes
one that is not there. The copying methods (`toReversed`, `toSorted`, `with`,
`toSpliced`) read only those places too, but their answer has a place for every
index, as the standard says, so they stay linear in the length. `fill` writes a
range of 16 places or more into the element vector directly when it may.

Suite `tests/suites/1051-the-moving-array-methods-walk-the-places-that-are-there.cpp`:
54 lines of answers that are Node's, and ten of them at ten million places that
must each finish in half a second — eight of the ten took 1.5 s before.
