# Finding 891 — attribute values kept their source spelling

CSSStyleRule `selectorText` and `cssText` returned the selector's source
quotes, rather than serializing attribute values as CSS strings. Both
Chromium 158 and jsdom 31 write double quotes for a single-quoted value.
Phase 891 decodes recognized value tokens and serializes them as double-quoted
strings, without changing the selector used by matching. On the starting main,
the rule-list differential's debt falls from 870 to 858, with no new debt.

The references disagree on unquoted identifiers: Chromium quotes them, jsdom
31 does not. This change follows Chromium there, not a two-reference result.
General selector serialization and namespace handling remain incomplete; see
[phase 891](../phases/891-attribute-value-serialization.md) for measurements,
verification and boundaries.
