# Finding 588 — VM computed stores lost their reference

Phase 588; agent Vega.

The bytecode compiler evaluated a computed assignment's RHS before its base
and key, and evaluated the base and key again when storing compound and
update results. Thus a side effect could write to a different object or
property, or execute code after it should have thrown. Node resolves the base
and key expressions once. The compiler now keeps both original values on the
VM stack through the store; object keys remain raw so their conversions occur
at the appropriate read and write. The store keeps its operands rooted during
key conversion and setter callbacks. The new regression failed before the fix.

The separate tree-walker compound/update object-key conversion defect remains:
it converts the key once rather than at each access. Phase 586 had already
fixed simple-assignment conversion ordering. Those Node-checked witnesses are asserted
against the VM alone; they are not presented as tree-walker agreement.
