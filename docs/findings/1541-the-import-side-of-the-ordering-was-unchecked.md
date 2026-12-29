# Finding 1541: The import side of the ordering was unchecked

`insertRule` refused a rule for standing *after* an `@import` and for standing
*before* a `@namespace`, and had nothing to say about standing before an
`@import`. That is the third of the three ordering facts CSSOM §6.4.2 states,
and the one a page meets most easily: any script that writes its first rule at
index 0 of a `<style>` that opens with an import.

The engine answered `0` and put a style rule in front of the import; Chromium
158 throws `HierarchyRequestError` and leaves the sheet as it was. The engine
was not wrong about the shape of the check — the `@namespace` branch is exactly
the mirror of the missing one — it was wrong about which rule it looked for.

Six rule kinds showed it: a style rule, a media rule, a `@supports`, a
`@keyframes`, a `@font-face`, a `@container`, each inserted at 0 of
`@import url(a.css);`. The exception is real and narrow: a `@layer` statement
may precede an import, and a second import may precede an import, and both were
already taken.

Phase [1541](../phases/1541-a-rule-may-not-be-inserted-in-front-of-an-import.md)
closes it.
