# `getComputedStyle` applies the rules of every `@supports` block, whatever its condition

Measured on 8 December 2026 by the landing session against Chromium 158,
`main` at `3b6e1d5`. Twelve paragraphs, each with one rule in an `@supports`
block of its own. What is painted follows the condition; what
`getComputedStyle` reads does not.

| the block | painted here | `getComputedStyle(p).color` here | Chromium |
| :--- | :--- | :--- | :--- |
| `@supports (display: grid) { #s1 { color: rgb(1, 1, 1) } }` | `rgb(1, 1, 1)` | `rgb(1, 1, 1)` | `rgb(1, 1, 1)` |
| `@supports (display: nonsense) { #s2 { color: rgb(2, 2, 2) } }` | the default | `rgb(2, 2, 2)` | `rgb(0, 0, 0)` |
| `@supports selector(:nonsense) { #s5 { color: rgb(5, 5, 5) } }` | the default | `rgb(5, 5, 5)` | `rgb(0, 0, 0)` |
| `@supports (display: grid) and (not (display: inline-grid)) { #s6 { … } }` | the default | `rgb(6, 6, 6)` | `rgb(0, 0, 0)` |

All twelve are read as applied. And `document.styleSheets[0].cssRules[k]`
of such a block has no `conditionText` (`undefined`; the condition's text in
Chromium).

Beside it, and not counted against this engine: a paragraph whose block is
`@supports (anchor-name: --a)` or `font-tech(color-COLRv1)` is not painted
in the block's colour here and is in Chromium, which has those features.
That is the right answer for an engine that does not have them.

**Still open:** the cascade `getComputedStyle` reads has to ask the
condition, as the one that paints does; and `conditionText`.
