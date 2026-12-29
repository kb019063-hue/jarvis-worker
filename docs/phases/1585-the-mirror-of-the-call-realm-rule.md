# Phase 1585: The mirror of the call-realm rule, measured and held

## What was wrong

Not the engine. Phase [1530](../phases/1530-a-call-runs-in-the-realm-of-the-function-it-calls.md)
made a call run in the realm of the function whose code it is, and the four
test262 tests it was opened for asked that of a *frame's* built-in called from
the page. The same rule read the other way — a *page's* built-in called from
the frame — was measured before that change, on `main` at `9142b32`, and gave
the caller's error:

```
JSON.parse from B: isA: false isB: true
A push from B: isA:false isB:true
A Object.assign() from B: isA:false isB:true
```

The task file that recorded it
([row 151](../tasks/1530-a-native-called-from-another-realm-runs-in-the-callers.md))
said "the same on `main` and here", and nobody measured it again after the
scope landed. So the row has said *open* since, and the suite that holds the
rule has been missing its mirror half — it was cut when the direction looked
unprovable, because `w.eval` answers from a realm of its own and an
`instanceof` written inside its string was not trustworthy.

## What changed

`tests/suites/1530-an-error-a-built-in-throws-is-its-own-realms.cpp` gains the
two checks it was missing, and the task file gains the measurement. Nothing in
the engine: it already answers this.

A function made by the frame's own `Function` is the frame's code however it is
invoked, so that is the caller used here — and the page's three built-ins and
the page's two constructors are passed to it as arguments, so nothing in the
check depends on which realm `w.eval` answers from, nor on a name resolving
through the frame's global.

## Verified

On `main` at `d8a4773`, the page's `JSON.parse('{oops}')`,
`Function.prototype.apply.call(1, null, [])` and `Object.assign()` called from
that frame function answer

```
json:page,apply:page,assign:page
```

and the frame's own three, called the same way, answer
`json:SyntaxError,apply:TypeError,assign:TypeError` — the frame's errors, which
is the control that says the first line is the direction and not a realm that
moved under everything.

The check discriminates: with `CallRealmScope`'s `t_current_realm = realm`
disabled and the suite rebuilt, check 7 fails on `"page,page,page"`, and with it
restored the suite passes. `make suite SUITE=tests/suites/1530-….cpp` passes,
and so does `make test` — every engine suite it runs, no count named here
because the next pull request to add one makes it wrong; `check_docs.py --base
origin/main` has 0 failures.

## Not in this phase

- **The row.** `AGENTS.md` row 151 still says open. Striking a row is the
  landing session's unless `docs/rules/files.md`'s note of 28 December 2026 is
  in force, and the change that would put it there (#1574, a row that no pull
  request may strike) was open when this was written. The row names this phase
  in its own file, so the session that strikes it has the link ready.
- **The other natives.** Three built-ins are checked: the three the task file
  measured. The rule is the scope's, so a fourth would follow from the three
  by construction, not by measurement.
