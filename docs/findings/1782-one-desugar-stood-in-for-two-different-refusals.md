# Finding 1782: one desugar stood in for two different refusals

Finding 1782, from Phase 1782.

## What was wrong

Sloppy-mode assignments to a call result are a runtime
ReferenceError, and the parser grew a desugar for them: parse the
call, parse and discard the right-hand side, throw when the
statement runs. The desugar's gate asked one question — does the
target look like a call (`is_call_expression`) — and that predicate
covers tagged templates as well as calls. It was then applied for
every assignment operator and at every target site. But the
grammar refuses two of the shapes the gate let through, at parse
time and in every mode: a tagged template's AssignmentTargetType
is invalid outright (`f()`` = 1` can never be a target), and a
logical assignment's target must be simple, which excludes calls
of both kinds (`f() &&= 1`). Those statements executed here —
evaluating the call, then throwing ReferenceError — where the
parse should have refused them unread.

## Where it came from

The desugar exists for web compatibility: old sloppy pages assign
to call results, and browsers evaluate the call before throwing.
It was written as a shape check on the target expression kind,
because for the plain shapes that motivated it — `f() = 1`,
`f() += 1`, `++f()`, `for (f() in o)` — the kind is the whole
story. The two distinctions it missed live in different places:
whether a runtime form of the error exists at all is a property of
the target's AssignmentTargetType (a plain call has one, a tagged
template does not), and whether a call may appear at all is a
property of the operator (logical assignment narrows its grammar
to simple targets). Neither is visible from the target's node
kind alone, and the gate — written once, reused at four sites —
never looked at either. In strict mode the same shapes were
already SyntaxErrors, which made the sloppy branch look like "the
lenient version of the strict refusal" rather than what it is: a
different refusal (runtime, not parse) that exists only for plain
calls under non-logical operators.

## Why it survived

Every shape a casual probe tries is one the desugar gets right:
plain assignment, compound assignment, prefix and postfix
increment, for-heads — all runtime ReferenceErrors in sloppy code
in both engines. The wrong shapes need a tagged template in target
position or a logical operator over a call — grammar corners,
exercised by exactly the test262 directories that encode them
(`assignmenttargettype`, `logical-assignment`), which sit outside
the graded default set. And because strict mode refused
everything, the sloppy/strict contrast — the only place the
desugar's boundary is visible from inside one engine — showed a
clean split that invited no closer look.
