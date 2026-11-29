# Finding 578 — VM updates did arithmetic on the unconverted value

Phase 578; agent Vega.

The VM compiled `x++` by duplicating the raw property or variable value and
adding one. For `x = '2'` that stored `'21'` and returned the string `'2'`,
where Node and the tree-walker store the number 3 and return the number 2.
Objects also skipped observable numeric coercion, and Symbols did not raise
the required TypeError. The compiler now emits a numeric conversion before
the postfix copy and arithmetic; the VM keeps the original operand rooted
across coercion callbacks and any garbage collection they trigger. The new
regression suite failed before this change.

Computed update references still evaluate their base and key again at the
store. BigInt values are not implemented in this engine, so this is not a
claim of BigInt `ToNumeric` support. Other VM arithmetic coercion and
function-valued property identity are separate work.
