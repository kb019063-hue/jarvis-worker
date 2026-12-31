# Finding 1647: the argument list took the proxy's realm

Finding 1647, from Phase 1647.

## What was wrong

The array a proxy's `apply` trap receives was made in the proxy's
creation realm, whichever realm called the proxy. §10.5.16 builds it
with `CreateArrayFromList` in the running execution context — the
caller's realm — before the trap is called. The construct trap's
list was right; the apply trap's was the mirror image, so the two
traps of one proxy disagreed about whose array they were holding.

## Where it came from

The callable proxy is a native function whose entry point forwards
to `js_proxy_apply`. Phase 1530 made every native call run under a
`CallRealmScope` that installs the callee's realm as current — right
for the callee's own steps — and `make_array` reads the current
realm's `array_proto`. The argument list is not one of the callee's
steps: it is the caller's preparation for the trap call, made in the
caller's context. The apply entry builds it after the scope has
switched; the construct entry, reached through `js_construct`,
builds its list before any switch happens. Same helper, two entry
points, two realms — and the difference between them is invisible
until a proxy crosses a realm boundary, which is why the same-realm
tests that dominate the proxy suites never saw it.

## Why it survived

Realm-crossing proxy calls are rare in the corpora: the graded
directories do not include `built-ins/Proxy`, and the one case that
measures it lives there. Everything about the array except its
prototype is realm-blind — elements, length, `Array.isArray` — so
the wrong realm shows only to a test that asks `constructor` or
compares prototypes across realms, i.e. exactly the test that
exists and was not graded.

## What the fix does

One prototype stamp in `js_proxy_apply`, from `js_caller_realm()` —
Phase 1530's name for the realm that is current again when the
innermost call returns, which is the realm `CreateArrayFromList`
specifies. No execution moves to the caller's realm; the trap still
runs in its own, and only the list object is stamped as the spec
stamps it.

## Lesson

`CallRealmScope` made "the current realm" mean the callee's for the
duration of a call, which is correct for callee steps and wrong for
the caller's preparations that happen to be built inside the entry
point. Every object a native entry creates on the caller's behalf —
argument lists first — has to ask which side of the call it belongs
to. `js_caller_realm()` exists for exactly that question; the
construct trap answered it by accident of entry order, the apply
trap now answers it on purpose.
