# Finding 1530: the realm a call ran in was whichever ran last

**Finding 1530** ([phase](../phases/1530-a-call-runs-in-the-realm-of-the-function-it-calls.md)):
§9.4 says the current Realm Record is the `[[Realm]]` of the running execution
context's Function. The engine kept one thread-local realm and changed it at
the wrong moments — never when a built-in ran, and only ever in one direction
when a script function ran. So an error the engine made belonged to whichever
realm had run last, which in a page with a frame is a different realm from
the one the standard names in two opposite cases at once.

## How it showed up

test262 at `2e58f87d8350` failed four tests of the graded set, all of them
`features: [cross-realm]`, all of them with the same sentence from the
harness: *"Expected a TypeError but got a different error constructor with
the same name"*. Two ask for the frame's error and two for the page's, which
is what made the defect one thing and not two:

| test | asks for | the engine gave |
| :--- | :--- | :--- |
| `Function/prototype/apply/this-not-callable-realm.js` | the frame's `TypeError` | the page's |
| `Function/prototype/apply/argarray-not-object-realm.js` | the frame's `TypeError` | the page's |
| `Function/internals/Construct/derived-return-val-realm.js` | the page's `TypeError` | the frame's |
| `Function/internals/Construct/derived-this-uninitialized-realm.js` | the page's `ReferenceError` | the frame's |

The reason the two pairs point opposite ways is that the realm is not a
property of the *caller* or of the *callee*; it is a property of the code
whose steps are running. A built-in's steps are its own realm's, so
`other.Function.prototype.apply` must throw `other`'s error however a page
reached it. `[[Construct]]`'s steps after a constructor's body are the
*caller's* — the body's execution context has ended — so a class of the
frame that returns `null` must throw the page's error.

## What the fix records

- A call is a realm scope. `CallRealmScope` remembers the realm on entry,
  makes the callee's current, and gives the caller's back in its destructor —
  on a throw as much as on a return, which is what keeps the engine's own
  errors in the realm of the throw site.
- The realm a scope will give back is itself readable (`js_caller_realm`),
  because two steps of `[[Construct]]` run *inside* the callee's C++ call
  frame but belong to the caller's realm. `finalize_derived_constructor`
  names it for the two errors it throws.
- `JsIntrinsics::current()` was added because a call must ask what the realm
  is before one exists: `get()` makes and installs the default realm, which
  is not something a call may do on the way in.

## Where it is visible besides errors

The realm an uncaught error is *reported* to is the same choice as the one it
is made in, and it had the same fault in reverse: after a throwing listener
unwound, the realm current at the host boundary was the caller's, so a
removed iframe's listener reported to the page's `onerror`. HTML reports to
the global of the code that raised the error, so `JsThrow` carries that realm
and `js_report_uncaught` takes it; `dom/events/event-listener-not-fully-active-callback.html`
is the subtest that says so.

## A realm can outlive itself

Every mechanism here hands a `JsIntrinsics*` across a boundary: the caller an
entry point remembers, the realm a `throw` was raised in, the realm a
`[[Construct]]` finishes in. The intrinsics die with their interpreter and
the pointer does not, and until this phase nothing asked whether it still
named a realm — no flag on a raw pointer, and the compiler cannot tell. The
sanitizer could: a freed `JsIntrinsics` read in `js_make_bare_error`, from a
canvas method whose caller's frame had been removed. `js_intrinsics_alive`
answers it now, at the error choke point and at the two places that remember
a realm, and the current realm stands in where a dead one would have been
used.

## What it does not fix

The same measurement in the other direction still fails: a page's built-in
called *from* a frame's code throws the frame's error (the page's
`JSON.parse` on `'{oops}'` gives the frame's `SyntaxError`), on `main` and
here alike. That is a different fault — the callee's recorded realm is the
page's, so the scope should already have switched — and it has its own row.

The realm of a *job* (a reaction, a timer, a frame callback) and of a
resumed *generator* is still whatever is current when it runs: those paths do
not go through a call, and neither has a record of the realm it was queued
in. A page that queues work in a frame and runs it from the page still reads
the page's realm inside it, which the standard does not ask for but nothing
in the corpora measures yet. Both are rows of the task's file.
