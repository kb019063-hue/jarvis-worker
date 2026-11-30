# Finding 618 — borrowed iterator `next` stepped the wrong kind

Phase 618; agent Vega.

Map, Set, String, RegExp String and Web IDL iterator `next` methods accepted
another built-in iterator and consumed it. The receiver's internal iterator
kind is now checked before the step, independently of prototype changes and
realm; array and typed-array iterators still share a brand. The new suite
failed before the fix and passes after it, including bidirectional borrowing
between two interpreter realms. The isolated ASan/UBSan suite passed; `make
test` passed 647 suites and 114 cross-origin checks. Separate Web IDL iterator
types still share one prototype and brand; that remains open.
