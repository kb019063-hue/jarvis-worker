# Phase 618 — iterator `next` checks its internal brand

Task: the wrong-kind `next` part of "What an iterator still is not"; finding
618; agent Vega.

## What was wrong

The array iterator `next` checked its receiver's kind since Phase 606, but the
Map, Set, String, RegExp String and Web IDL iterator `next` functions accepted
any built-in iterator. A borrowed method could step and consume an iterator of
another kind instead of throwing a TypeError. A script can change an
iterator's prototype, so checking its current prototype instead would not be
an adequate brand check.

## What changed

`IteratorState` records an enum identifying the iterator kind at creation;
each installed `next` closes over its own kind and compares it before stepping.
The kind is independent of the realm and current prototype. Array and typed
array iterators intentionally share a brand. The existing single Web IDL
iterator prototype has one shared brand; different Web IDL iterator types are
not separated by this change. Rejected calls do not consume the receiver.

## Verification

`make -j2 suite SUITE=tests/suites/618-iterator-next-brands.cpp` failed before
the fix: 25 wrong-kind calls stepped their receiver. It passes after the fix.
The suite covers the six-kind matrix, forged receivers, non-consumption,
exhausted iterators, changed prototypes, GC, and ordinary/typed array borrowing.
It also borrows Map `next` in both directions between two interpreters after
asserting their iterator prototypes differ. The script matrix agrees with
Node v22.22.3; Node's Web IDL TypeError is a subclass, so its name rather than
exact prototype is checked. `make -j2 asan-suite
SUITE=tests/suites/618-iterator-next-brands.cpp` passed the suite alone.
`make test` passed 647 suites and 114 cross-origin checks; `make conformance`
1973/1973; JS 1153/1158 and everyday 90/90; DOM 678/678; URL 1188/1188;
XML 1718/1718; WPT 9570/9824 with no unlisted failures. `make diff-trees`,
`PYTHONPATH=/tmp/618-pylibs make diff-xml` (with lxml installed there), and
`make fuzz` passed. `make verify-collection-iterators` passed 33/34 and `make
gc-oracle` passed. Pinned test262 iterator-prototype directories (`python3
tools/conformance/run_test262.py built-ins/ArrayIteratorPrototype
built-ins/MapIteratorPrototype built-ins/SetIteratorPrototype
built-ins/StringIteratorPrototype built-ins/RegExpStringIteratorPrototype
--jobs 2`) passed 72/73; the remaining detach case needs `$262`. Full sanitizer
and deep jobs are CI's.

## Still open

Web IDL iterator kinds such as URLSearchParams and FormData still share a
prototype and brand; symbol-key representation and RegExp String Iterator
`return` remain separate work. An iframe probe produced a foreign Map iterator
with the caller's prototype; cross-realm coverage above deliberately uses two
actual interpreter realms instead and makes no claim to fix that issue.
