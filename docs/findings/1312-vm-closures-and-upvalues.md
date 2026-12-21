# Finding 1312 — the bytecode VM refused all closures and NFE self-references

Until Phase 1312 the bytecode compiler rejected every reference to an enclosing
frame's local binding and every named function expression self-reference via
`reject_enclosing_local` (added in Phase 958 so closures would refuse rather
than silently fall back to globals). Eighteen entries in
`tools/conformance/verify_bytecode_agreement.py`'s `REFUSES` list represented
that gap.

Two subtle hazards appeared while implementing upvalue cells on top of the
existing VM and GC:

1. **Closing order on `ReturnStmt` unwinding**: when returning through an
   active handler whose `target.locals < m_locals.size()`, the compiler stores
   the pending return value into slot `target.locals` with `OpSetLocal`. Any
   captured upvalue pointing at `target.locals` or above must be closed *before*
   that `OpSetLocal` executes, otherwise the return value overwrites the
   captured variable's cell snapshot.
2. **GC rooting across `VM::run()`**: open upvalue cells live in
   `VM::m_open_upvalues` before their closures are popped or even while only
   reachable on the active stack. Registering `m_stack`, `m_object_patterns`,
   and `m_open_upvalues` through an RAII `VmRootGuard` in `VM::interpret()`
   keeps open cells rooted across automatic GC cycles triggered mid-execution.

Fixed in [Phase 1312](../phases/1312-vm-closures-and-upvalues.md), moving 18
cases from `REFUSES` to `AGREE` (**968/968 agree, 13 refused**).
