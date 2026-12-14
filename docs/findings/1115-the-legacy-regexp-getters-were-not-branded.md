# The legacy `RegExp` getters were not branded, and every name carried a setter

**Finding 1115, Phase 1115.** Annex B.2.5.2's nineteen legacy static
accessors on `RegExp` were installed without the two things the
standard's own text gives them. `GetLegacyRegExpStaticProperty(C,
thisValue, …)` — B.2.5.3, step 2 — is `If SameValue(C, thisValue) is
false, throw a TypeError`, and `SetLegacyRegExpStaticProperty` (B.2.5.4,
step 1) repeats it; here the getters answered the stored string for any
receiver at all, `desc.get.call({})`, a subclass constructor, a
primitive. And `Object.getOwnPropertyDescriptor(RegExp, "$1").set` was a
function that swallowed its argument, where B.2.5.2's table gives a
setter to `input`/`$_` alone and `[[Set]]: undefined` to the other
seventeen — which `prop-desc.js` in test262 reads off the descriptor
directly. Seventeen of the twenty-four tests in
`annexB/built-ins/RegExp/legacy-accessors` fail on that pair
(six `this-not-regexp-constructor`, six `this-subclass-constructor`,
five `prop-desc`).

## The three oracles, line by line

The probe (`tools/watch/chrome.sh`'s contract: one page, one script,
`OUT` per line) was run under Node v22.22.3, Chromium 158 (the package
`@sparticuz/chromium`, which `chrome.sh` puts in `build/reference` when
`WATCH_SANDBOX` is the repository root), and this engine. Node and
Chromium 158 answer **identically** — they are the same V8 behaviour
from two packages — and both disagree with the standard on fifteen
lines:

| line | Node v22.22.3 | Chromium 158 | this engine, after | the standard |
| :--- | :--- | :--- | :--- | :--- |
| `desc-$1` (typeof get, typeof set) | `function, function` | `function, function` | `function, undefined` | `function, undefined` (B.2.5.2's table) |
| `desc-lastMatch` | `function, function` | `function, function` | `function, undefined` | `function, undefined` |
| `get-object` … `get-function` (a `{}`, `undefined`, `null`, `42`, `'x'`, `/ /`, `RegExp.prototype`, a plain function) | the stored string | the stored string | `THROW:TypeError` | `TypeError` (B.2.5.3 step 2) |
| `get-global` (`get.call(globalThis)`) | the stored string | the stored string | `THROW:TypeError` | `TypeError` |
| `set-object` (`input` setter `.call({}, 'q')`) | `ok` | `ok` | `THROW:TypeError` | `TypeError` (B.2.5.4 step 1) |
| `subclass-get` / `subclass-set` (`MyRegExp.$1`, `MyRegExp.input = 'q'`) | `b` / `ok` | `b` / `ok` | `THROW:TypeError` ×2 | `TypeError` (the receiver is the subclass, not `%RegExp%`) |
| `strict-write` (strict assignment to `RegExp.lastMatch`) | `b` (inert setter drops it) | `b` | `THROW:TypeError` | `TypeError` (an accessor with no setter) |

And the lines the two agree on, unchanged here: the valid-receiver
reads (`get-self` = `b`), the descriptor's setter on `input`/`$_`
(`function,1,set input`), `set-self` (writing through the setter with
`RegExp` as receiver), and the sloppy writes, which are a silent no-op
in the standard (`sloppy-write` = `b`) exactly as the inert setters
left them in Node. So the standard leads the browser on fifteen lines
of this probe — this is a `docs/rules/landing.md`, "Where the standard
leads" case, and the pull request's note carries the second measure
(test262's own files, run with both binaries) and a pattern for the
third condition.

## What the change is

Two installers replace the one: `accessor_with_setter` for `input` and
`$_`, `getter_only` for the other seventeen (whose descriptor's `set`
is now `undefined`). Every getter is wrapped in one brand check —
`SameValue(C, thisValue)`, where C is the realm's own constructor — and
the setter carries the same check before it (ToString of the argument
stays as it was, step 3). C is compared by `identity()`, the pointer
`strict_equals` compares for functions: the constructor's payload
address.

That last choice is the one the garbage collector dictated. The first
working version captured the constructor's `JsValue` in the wrapper's
`std::function`; suite 1008's GC balance then showed a realm leaving
eighty-six cells behind (`baseline=2120 after=2206`). The collector
counts what it can enumerate — cell properties, scope bindings, a
payload's `captured` vector — and treats every other holder as an
outside root; a `JsValue` in a `std::function` capture is such a
holder, so the constructor's payload, its property map and every
accessor cell were rooted for ever. The wrapper now captures the bare
identity pointer instead (nothing the collector can see, like the
`shared_ptr<LegacyRegExpStatics>` the readers already captured), and
the balance is back to zero. A second attempt — registering the
constructor in `set_payload_captured` and reading it through
`current_captured()`, the way a script closure is counted — still left
twenty-four cells per realm. The reading: an unmarked payload's
`captured` vector is never emptied (only scopes are), so the
payload-to-payload cycle through the constructor's property map does
not die by refcount alone, and something in that cluster stays marked;
whatever the exact step, the measured balance is not zero, and the bare
pointer is both invisible and leak-free.

## Still open here

- The six `this-cross-realm-constructor.js` files want the test262
  `$262` harness object, which no runner in this tree provides; the
  gap is named by several tasks and is none of this one's.
- `lastParen` remains the span of the highest-numbered group rather
  than the last that participated (`/(a)|(b)/.exec("a")` answers `""`,
  as Node does) — finding 1077's deliberate divergence, untouched.
- B.2.5.1 step 2's refusal of a subclass receiver in
  `RegExp.prototype.compile` is still deliberately unfollowed (Node
  accepts `new R("a").compile("b")`), finding 1077.
