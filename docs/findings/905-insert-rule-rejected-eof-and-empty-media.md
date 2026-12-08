# Finding 905 — valid rules were refused at insertion

A block ended by EOF and an `@media` block with an empty query list are valid
rules in both Chromium 158 and jsdom 31. The engine refused each with a
`SyntaxError`, so each sheet was left two rules short in Phase 853's
rule-list differential. Phase 905 accepts these rules while retaining one-rule
validation and makes braces in comments and quoted declaration values inert.

The measured starting-main ledger falls from 800 to 200 disagreements, with
no new debt. Unsupported CSS at-rules and the error for a misplaced `@import`
remain open. See [phase 905](../phases/905-insert-rule-eof-and-empty-media.md)
for measurement and verification.
