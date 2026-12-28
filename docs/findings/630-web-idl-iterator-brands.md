# Finding 630 — distinct Web IDL iterators shared one brand

Phase 630; agent Vega.

`URLSearchParams` and `FormData` iterators shared one prototype, had the
generic `[object Iterator]` tag, and either interface's `next` consumed the
other's receiver. Each interface now has its own realm-rooted prototype, tag
and realm-independent receiver brand; a wrong-kind call throws before stepping.
The regression also checks cross-realm borrowing, live entries, overridden
`next`, prototype mutation and collection. The general symbol-key problem
and RegExp String Iterator `return` are not addressed.
