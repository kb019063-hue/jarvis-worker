# Finding 1415: the symbol keys were stranded at the proxy border

Finding 1415, from Phase 1415.

## What was wrong

One assumption travelled through every Object builtin that copies or
describes keys: that the string keys and the symbol keys of an object can
be listed separately and rejoined, because the symbols are recoverable
from the object's own property table. `reflected_own_keys` therefore
answered strings only — deliberately, and correctly for `Object.keys` —
and `assign_keys` appended the symbols it found in `own_table`.

A proxy falsifies both halves. It has no property table: its keys live in
its target and in its handler's traps, so there was nothing to recover
from and every proxy symbol key vanished from `Object.assign`,
`Object.getOwnPropertyDescriptors`, freeze/seal and the integrity tests.
And where the rejoining order for an ordinary object genuinely is
"strings, then symbols", a proxy's `[[OwnPropertyKeys]]` is a list a
handler authored, symbols interleaved in whatever order it chose — the
rejoin could not have reproduced it even with the keys in hand.

The same border stranded three smaller things. `defineProperties`
enumerated its source with the string-only list, so symbol-keyed entries
dropped even from plain sources. Freeze/seal over a proxy walked the
string list and sent the data shape to accessors without ever asking what
each property was. And `Object.prototype.toString` asked for the tag
before `IsArray` and never asked `IsArray` of a proxy, so an array proxy
branded `[object Object]` — and a BigInt, which has no builtinTag at all,
branded itself `[object BigInt]` from an invented fallback.

## Where it came from

The string-only list predates Proxy support: it is the list `Object.keys`
and friends need, and `assign_keys`' own-table recovery was written (and
repaired once already, for native functions' loose tables) around the
assumption that every object whose keys are copied has a table to copy
them from. When Proxy arrived (Phase 1323), `reflected_own_keys` gained a
proxy branch that filtered the trap's list down to strings — with a
comment saying the symbol-keyed ones "belong to getOwnPropertySymbols" —
but the consumers that needed symbols kept asking the string list and the
empty table. The proxy branch of `Object.getOwnPropertySymbols` was
written correctly at the same time, which is why `getOwnPropertySymbols`
listed a proxy's symbols while `getOwnPropertyDescriptors` of the same
proxy did not: the two answers were maintained in different places and
only one of them knew about the border.

## Why it survived

Each consumer failed in a different dialect — a missing entry, a wrong
trap-call order, a descriptor with the wrong fields, a brand — and the
test262 cases that name them are scattered across Object, Proxy and
Reflect. The wide run showed 17 failures in 3874, easy to file as the
usual long tail. The connect-the-dots fact was that every one of them
except the resizable-buffer freeze passed through `assign_keys` or
`reflected_own_keys`: the symbol keys were not lost in seventeen places,
they were lost in one place, seventeen times.

## What the fix does

`assign_keys` now asks a proxy for its own list — `js_proxy_own_keys`,
trap order and all — and consults each key's descriptor in that order for
the enumerable-only ask; `Object.assign` and freeze consult descriptors
as they reach each key, once, the way the standard's loops are written;
`defineProperties`/`create` enumerate their source through the same list;
and `object_tag` asks `IsArray` (through the proxy-aware helper, revoked
check included) before the tag lookup, with no BigInt fallback. Freeze
and seal also refuse a resizable-backed typed array at the
`[[PreventExtensions]]` step, which is where Chromium refuses it, and the
proxy defineProperty invariants learned that a generic partial descriptor
is compatible with either kind of non-configurable target.

## Lesson

An internal method's answer is a list, not a set of halves. Splitting
`[[OwnPropertyKeys]]` into a string list plus a table recovery works
exactly as long as every object is an ordinary object with a table;
the moment a proxy can author the list, the split itself is the defect,
and every consumer inherits it silently.
