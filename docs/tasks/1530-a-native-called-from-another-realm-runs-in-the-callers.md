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

## Files

`src/js/JsValue.cpp` (`call_realm`, `call_with_this`), `src/js/JsOps.cpp`
(`CallRealmScope`, `js_make_native`), and whichever of the two is wrong.

## Described in

ECMA-262 §9.4 (the current Realm Record), §10.2.4 (`[[Realm]]` of a
built-in function), §7.3.36 (GetFunctionRealm); Phase 1530's write-up, which
found it and did not fix it
([phase](docs/phases/1530-a-call-runs-in-the-realm-of-the-function-it-calls.md)).

## Note

Run it with an `<iframe>`, as suites 452, 1330 and 1530 do: in one realm
there is no difference to see. A `Map` keyed across the boundary is the way
to tell a wrapper from the object itself.
