# A native called from another realm runs in the caller's realm

**A native called from another realm runs in the caller's realm.** The page's
`JSON.parse`, `Object.assign` and `Array.prototype.push` throw the *frame's*
`SyntaxError`/`TypeError` when the call is made from a frame's code; the
standard makes the built-in's steps its own realm's, so each should be the
page's (§9.4, §10.2.4). Measured 27 December 2026 on `main` at `9142b32` and
on Phase 1530's tree, the same either way, with `$262.createRealm()`'s
iframe:

```js
w.eval('(function (p) { try { p("{oops}"); } catch (e) { return e; } })(JSON.parse)')
  instanceof SyntaxError        // false: the page's own SyntaxError
w.eval('(function (p) { try { p(); } catch (e) { return e; } })(Object.assign)')
  instanceof TypeError          // false
```

It is not what Phase 1530 fixed. That phase made a *call* a realm scope
(`CallRealmScope`), and the four `-realm` tests that asked for the callee's
realm now pass in both directions. This is the case where the callee is a
built-in of the *page* and the caller is the frame: the call enters, the
callee's recorded `[[Realm]]` (Phase 1330's `Extra::realm`) says the page's
realm, and the error still comes out the frame's — so either the value that
is invoked is not the page's function object, or its realm is not the one the
guard asks for. A probe rules out a wrapper: a `Map` keyed by the page's
`Function.prototype.apply` finds it from inside the frame (`m.get(x)` answers
the page's entry), so the object crossing the boundary is the page's own.

**Still open:** the cause, and the fix. The next step is to print the realm
`js_make_native` recorded for the page's `JSON.parse`, and the realm
`call_realm()` answers for it, in the same run that shows the error; they
disagree, and which one is wrong is the whole of it. Nothing else in the
corpora measures this direction, which is why it has stood: every test262
`-realm` case this repository runs calls *into* a frame, and this is the
mirror.

## Done in Phase 1530 — measured 29 December 2026

The call's realm scope fixed this too, in the same change that fixed the other
direction, and nothing above was re-measured after it landed. On `main` at
`d8a4773`, a function made by the frame's own `Function` and called from the
page with the page's built-ins as arguments — the mirror of the paragraph
before, the frame's code calling the page's functions — answers

```
JSON.parse('{oops}')            -> the page's SyntaxError   (was the frame's)
Function.prototype.apply.call(1) -> the page's TypeError    (was the frame's)
Object.assign()                 -> the page's TypeError     (was the frame's)
```

and the frame's own `JSON.parse`, `apply` and `Object.assign`, called the same
way, still throw the frame's: `json:page,apply:page,assign:page` with the
page's three and `json:SyntaxError,apply:TypeError,assign:TypeError` with the
frame's. The mechanism is the one the phase is about: `CallRealmScope` makes
the callee's realm current, so a built-in's own steps throw its own realm's
error whichever side of the boundary its caller is on. The measurement before
the phase — `main` at `9142b32`, in this file's first version — was
`isA: false isB: true`: the frame's error, as written above.

Phase 1585 adds the measurement above to this file and the two checks to
`tests/suites/1530-an-error-a-built-in-throws-is-its-own-realms.cpp` (its 7
and 8) ([phase](../phases/1585-the-mirror-of-the-call-realm-rule.md),
[finding](../findings/1585-the-scope-that-fixed-the-mirror-too.md)). With the scope's `t_current_realm = realm` disabled
and the suite rebuilt, check 7 fails — so the check is the direction and not a
coincidence of the run. The row in AGENTS.md still says open: striking a row is
the landing session's while no rule lets a later pull request do it
(`docs/rules/files.md`, 28 December 2026; #1574 proposes the rule).

## Files

Where it was, not where it is: `src/js/JsValue.cpp`'s call entry points and
`src/js/JsOps.cpp`'s `CallRealmScope` — the fix is in the tree, and what a
change here needs now is the suite's checks 7 and 8 kept passing.

## Described in

ECMA-262 §9.4 (the current Realm Record), §10.2.4 (`[[Realm]]` of a
built-in function), §7.3.36 (GetFunctionRealm); Phase 1530's write-up, which
found it and did not fix it
([phase](docs/phases/1530-a-call-runs-in-the-realm-of-the-function-it-calls.md)).

## Note

Run it with an `<iframe>`, as suites 452, 1330 and 1530 do: in one realm
there is no difference to see. A `Map` keyed across the boundary is the way
to tell a wrapper from the object itself.
