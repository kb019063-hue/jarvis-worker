# Finding 1535: the rejection counter was the exit status

Finding 1535, from Phase 1535.

## What was wrong

Two different events shared one counter. An uncaught exception is the
script failing: it aborted the run, and a shell that reports it
through the exit status is telling the truth. An unhandled rejection
is a host report about a promise the script already finished with:
the script completed, and the only thing wrong is that nobody was
listening. `js_report_unhandled_rejection` was written after
`js_report_uncaught` by copying its shape — print, increment — and
`main` then used the one counter for both, so the second event
inherited the first's consequences.

The visible symptom was not a wrong answer anywhere in JavaScript
semantics. It was 25 test262 files in `built-ins/Promise` failing with
their assertions passing: each constructs a rejection and drops it
(the combinator close cases drop the result promise on purpose), and
the run was marked failed by the diagnostic line itself.

## Where it came from

Suite 522 made `js_uncaught_error_count` a testable observable — "the
report still happens exactly once" — and the count it reads is the
total. That was a good contract for the report. The accident is that
`main`'s exit status, older than the suite, reads the same function:
nobody chose "an ignored rejection fails the script"; the counter
just had one name, and both callers took it at face value. The
combinators' close behaviour, the obvious suspect for 18 of the 25
failures, turned out to be correct already, which is how the counter
stayed hidden: everyone (this phase included, on first read) went
looking in `Promise.cpp`.

## Why it survived

`built-ins/Promise` is not in the graded directories, so the failures
were invisible to the numbers every phase quotes. And the failure
text — `Uncaught (in promise) Test262Error` — reads like the test's
own assertion machinery complaining, not like a shell exit code.
Inside the engine's pages the same counter is harmless: a page load
does not exit nonzero for its own diagnostics, and the
`unhandledrejection` event is a separate path. Only the one-shot
script modes turned a report into a verdict.

## What the fix does

The exception reports increment a second counter beside the total;
the rejection report increments only the total; `--run-js` and
`--run-script` exit on the exception count. Everything a user sees is
unchanged except the exit status of a script whose only failure is
dropping a promise: still reported, word for word, no longer a
failure. `js_uncaught_error_count` keeps its meaning (total reports)
so suite 522's contract is untouched.

## Lesson

A counter named for what it counts in tests will eventually be read
as a verdict by whatever runs the process. When two events are
reported in one voice ("Uncaught …"), they still need separate
consequences if only one of them is a failure — count them apart
from the start, or the first caller that needs a total will quietly
decide the question for both.
