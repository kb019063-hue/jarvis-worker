# Finding 1025 — a scalar product of a comparison function was echoed

`calc(min(10px, 2em) * 2)` kept its authored order instead of the
`calc(2 * min(10px, 2em))` both references write. Phase 1025 canonicalizes
isolated scalar products without rewriting a sum of functions. The independent
shared probe heals 114 browser differences without losing any and matches
jsdom on all 196 answers. [Phase 1025](../phases/1025-calc-comparison-products.md)
records the commands, reference disagreements and remaining work.
