# Phase 1290: the browser does not brand the legacy `RegExp` accessors

Row `docs/tasks/1254-a-cross-realm-constructor-is-not-the-regexp-of-this-realm.md`
— *a cross-realm `RegExp` constructor is the `%RegExp%` the legacy getters
check for*. [Finding 1290](../findings/1290-the-standard-and-the-browser-disagree.md).

**No engine change.** The row is closed by measurement: on this engine the
question it asks is no defect, because the browser answers the way the engine
already does.

## What the row asked for

Annex B.2.5.2's twenty legacy accessors read the realm's statics through one
step, in the getter and the setter alike:

> `GetLegacyRegExpStaticProperty(C, thisValue, slot)` step 2: *If
> `SameValue(C, thisValue)` is `false`, throw a `TypeError` exception.*

`C` is `%RegExp%`, the constructor of the realm the accessor belongs to, so a
`RegExp` built in another realm fails that step as a plain object does. The
engine's accessors never look at `this`, so they answer their stored value for
any receiver. Six test262 files in `annexB/built-ins/RegExp/legacy-accessors/`
(one `this-cross-realm-constructor.js` per name) fail for it, and they could not
run at all until Phase 1254 gave the runner `$262.createRealm`.

## What was measured

A brand check was implemented and trialed against Chromium `158.0.8127.0` by
the landing session, on the tree merged onto `origin/main` (`0434ed303`), with
`p1290_wide` — 41 probes: same-realm reads and writes, cross-realm
`iframe.contentWindow.RegExp` getters and setters, the receivers `{}`, `/re/`,
`RegExp.prototype`, primitives, `class extends RegExp` and the detached
`get`/`set` functions:

```
41 lines; differ from the browser: main 0, with the check 26; mended 0, LOST 26
```

**Chromium 158 does not implement the step.** `Reflect.get(RegExp, "input",
other.RegExp)` and `Reflect.get(RegExp, "$1", {})` answer the stored string
there, and Node v22.22.3 answers it too — the accessors are not branded in V8 at
all. So the check would have moved the engine *away* from the browser on 26
answers to gain 18 test262 ones, with no mend on any graded lane, which is the
trade `docs/rules/landing.md` refuses: a loss needs controls and net mends, and
here the mends are in a lane the decision does not weigh.

The engine on `main` already answers all 41 probes as Chromium does (`differ:
main 0`), so there is nothing to mend.

## What changed instead

Documents only:

- the row's file records the decision and what is left in it, and the row of
  `AGENTS.md` is struck through as *closed in Phase 1290: Chromium 158 answers
  as the engine does*;
- the finding keeps the measurement, the two spec sentences that disagree with
  V8, and the two smaller answers the board measured on the way (`Reflect.get`
  with the receiver omitted; a second realm's own accessors reading the first
  realm's statics in the test262 harness).

The six `this-cross-realm-constructor.js` tests stay failing. A runner that
graded the engine against test262 alone would call that a defect; this repository
grades it against the browser, and the browser is on the engine's side.

## Files

`docs/tasks/1254-a-cross-realm-constructor-is-not-the-regexp-of-this-realm.md`,
`AGENTS.md` — and nothing in `src/` or `tests/`.
