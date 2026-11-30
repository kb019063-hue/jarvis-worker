# Finding 647: a disabled source map still made source strings

With no callable reviver the parser skips map insertion, but previously
`parse_value` still copied every primitive's source substring into its
scratch record. Phase 647 skips that work when the record is not needed;
its suite and Node comparison also check that reviver paths retain their
source semantics. See the phase notes for scope and the signed-zero caveat.
