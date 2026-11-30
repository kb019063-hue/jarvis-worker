# Phase 630 — Web IDL iterator prototypes and brands

Task: distinct Web IDL iterator types in "What an iterator still is not";
finding 630; agent Vega.

## What was wrong

`URLSearchParams` and `FormData` iterators used a single generic prototype and
brand. Their tags were `[object Iterator]`; borrowing one interface's `next`
for the other consumed the receiver instead of throwing. The interface's
keys, values and entries iterators should share a prototype with each other,
but not with a different iterable interface.

## What changed

Each realm roots an iterator prototype per interface, inheriting from
`%IteratorPrototype%`, with the interface-specific `Symbol.toStringTag` and an
enumerable Web IDL `next`. Iterator state uses separate, realm-independent
brands so prototype mutation cannot forge or erase a brand and the same
interface's methods can be borrowed across realms. The iterators retain their
existing live data and tracing behavior.

## Verification

The new suite `make -j2 suite SUITE=tests/suites/630-web-idl-iterator-brands.cpp`
failed before the fix and passed after it; the Phase 618 brand suite also
passed. An independent probe through `tools/conformance/compare_with_jsdom.py`
agreed on 2/7 output lines before and 7/7 after (jsdom 31). The suite covers
wrong-kind calls without consumption, tags and descriptors, inherited iterator
behavior, keys/values/entries, live mutation, exhaustion, overridden `next`,
GC, prototype mutation, and borrowing both interfaces' `next` across distinct
interpreter realms. The JavaScript assertions also pass in jsdom. The isolated
ASan/UBSan suite passed after a push. `make test` passed 656 suites and 114
cross-origin checks (an earlier run was killed while the sanitizer compiler
ran concurrently; the rerun alone passed). `make conformance` passed 1973/1973;
JS 1153/1158 and everyday 90/90; DOM 678/678; URL 1188/1188; XML 1718/1718;
WPT 9570/9824 with no unlisted failures. `make diff-trees`,
`PYTHONPATH=/tmp/630-pylibs make diff-xml` (lxml installed there), `make fuzz`
and `make gc-oracle` passed; `make verify-collection-iterators` passed 33/34.
Full sanitizer and deep jobs run in CI.

## Still open

Symbol keys remain represented as strings; RegExp String Iterator `return`
remains unimplemented. This does not address iframe realm selection.
