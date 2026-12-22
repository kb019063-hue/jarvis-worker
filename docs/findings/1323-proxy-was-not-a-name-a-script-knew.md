# Finding 1323: `Proxy` was not a name a script knew

**Date:** 2026-12-21
**Phase:** [`1323`](../phases/1323-proxy-traps-answer-for-every-internal-method.md)

`globalThis.Proxy` did not exist. Not "was partial": `typeof Proxy` answered
`undefined`, `new Proxy(target, handler)` threw `TypeError: Proxy is not
defined` on the property read, and with it went the whole meta-programming
tier of the language — the library patterns that interpose on property access
(`get`/`set` traps behind a store), the validation wrappers (`has`,
`deleteProperty`, `defineProperty`), the observability layer (`ownKeys`,
`getOwnPropertyDescriptor`, `apply`, `construct`), and `Proxy.revocable`, the
one way a script hands out an object it can switch off.

The absence hid behind the ordinary paths. A plain object that happened to
hold the data answered most reads, `Object.defineProperty` answered the
integrity questions, and `Reflect` did not exist either — so nothing a page
could ask for answered "is this interposed?" until the script itself died
with `Proxy is not defined`. The corpora could not see it the way they could
not see `Intl` (finding 1311): the DOM corpus was recorded from jsdom, the
reftests print pixels, and test262's `built-ins/Proxy` directory — 310 tests
of trap order, receiver plumbing, revocation and invariants — ran against a
global that did not exist, so all 310 failed and the number had nowhere to
fall but up.

## The part that is easy to get wrong

A proxy is not a wrapper object. It is the same internal-method surface every
object answers, with the handler consulted first and the target underneath —
and the two questions an engine has to keep apart are the two both V8 and the
standard keep apart:

- **`in` asks the has trap; `Object.prototype.hasOwnProperty` asks the
  getOwnPropertyDescriptor path.** Routing the second through the first (or
  the first through the second) makes a handler that carries only one of the
  two traps answer the other question, and test262's `has/trap-is-*` family
  catches exactly that.
- **A write through a prototype chain carries a receiver**, and the steps are
  ordered: the target's chain decides the descriptor, then the *receiver's*
  own descriptor is asked (`[[GetOwnProperty]]` — a proxy receiver's gopd
  trap runs), then the receiver's `[[DefineOwnProperty]]` (its defineProperty
  trap runs). Asking the define first, or handing the trap a half descriptor
  where the standard's CreateDataProperty shape has
  `writable`/`enumerable`/`configurable` true, is observable from script.

The invariants are the other half. A trap may claim anything, but the target
holds the truth: a non-configurable property cannot be reported configurable,
a non-writable one cannot be reported writable or with a different value, a
non-extensible target cannot gain properties (`defineProperty`, `ownKeys`,
`deleteProperty` all refuse), and `preventExtensions` may not claim success
over a target it did not make non-extensible. Each refusal has a sentence of
its own in V8, measured against Node v22.22.3, and the sentences are the
suite.
