# Finding 1290 — the standard and the browser disagree, and the engine follows the browser

Row `docs/tasks/1254-a-cross-realm-constructor-is-not-the-regexp-of-this-realm.md`.

The row is written from six test262 files that ask a real question about Annex
B.2.5.2, and the answer turns out not to be an engine defect at all:

```
get RegExp.input  (B.2.5.2, and its sibling accessors)
  1. Return ? GetLegacyRegExpStaticProperty(%RegExp%, this value, [[RegExpInput]]).

GetLegacyRegExpStaticProperty( C, thisValue, internalSlotName )
  1. Assert C is an object that has an internal slot named internalSlotName.
  2. If SameValue(C, thisValue) is false, throw a TypeError exception.
```

`C` is the constructor of the realm the accessor belongs to, so a `RegExp`
built in another realm is not it and the step says to throw. The engine threw
nothing — it reads `this` nowhere — and neither does the browser. Measured:

```
Chromium 158.0.8127.0, 41 probes (p1290_wide)   main: 0 differ
the same probes with the brand check added:            26 differ, 0 mended
Node v22.22.3:  get.call({})  ->  the stored string;  get.call(otherRegExp) -> the stored string
```

V8 does not implement the step, in Chromium or in Node. So the row's premise —
that this engine and the browser agree on everything here but the realm test —
is right, and the conclusion it draws from that is wrong: the realm test is not
missing from the engine, it is missing from the *browser*, and a repository that
grades against the browser must keep answering the stored value.

## Why this is worth a finding rather than a shrug

The row, and the six test262 files behind it, read as an engine bug because
test262 is normative and the engine fails it. Had the check been written without
a browser trial it would have looked like a clean win: eighteen tests move, no
lane in the repository reports anything, and the suite it changes is one whose
own header already says test262 and Node disagree there. What catches it is the
measurement the row did not ask for — a differential of the same declarations
against Chromium — and that is why the landing session runs one on every pull
request that claims a graded answer.

The same measurement found two smaller things, neither of which this row owns:

- `Reflect.get(RegExp, 'input')` with the receiver **omitted** answers the
  stored value in both engines; with the receiver `undefined` the engine hands
  the getter `undefined` and a branded accessor would refuse it. The
  substitution is `Reflect.get`'s own step, not the accessor's.
- In the test262 harness a second realm's own accessors read the **first**
  realm's statics (`other.eval('RegExp.input')` answers the parent's value).
  Nothing in `legacy-accessors/` asks it; it is a realm-installation question
  and it is measured in the phase page for whoever takes it.

## Where it stands

Closed in Phase 1290
(`docs/phases/1290-the-browser-does-not-brand-the-legacy-accessors.md`) with no
engine change. The six `this-cross-realm-constructor.js` tests stay failing, as
do the five `prop-desc.js` ones (B.2.5.2 gives a `set` to `input`/`$_` only, and
V8 fails those too). Phase 1077's standing sentence — the accessors are not
branded, because Node is the oracle — was right, and this row was the one that
doubted it.
