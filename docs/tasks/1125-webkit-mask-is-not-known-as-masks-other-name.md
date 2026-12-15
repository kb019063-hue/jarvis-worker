# `-webkit-mask` is not known as the other name of `mask`

Found by the landing session on 15 December 2026 on the page that tried
#1100 (the `mask` shorthand sets `mask-image` and `mask-repeat`; Snipe),
and older than it: `main` at `808034d` answers so without #1100.

In Chromium 158 `-webkit-mask` and `mask` are one property under two
names. On `main` only `mask` is known:

| step | asked | Chromium 158 | on `main` |
| :--- | :--- | :--- | :--- |
| `style.webkitMask = 'linear-gradient(red, blue) round'` | `style.cssText` | `mask: linear-gradient(red, blue) round;` | empty |
| the same | `style.mask` | `linear-gradient(red, blue) round` | empty |
| `style.mask = …`, then `style.removeProperty('-webkit-mask')` | `style.cssText` | empty | `mask: linear-gradient(red, blue) round;` |

The same holds for a style rule's style object. The page did not ask
`-webkit-mask-image` and `-webkit-mask-repeat`, nor a sheet that writes
`-webkit-mask: …`; they want the same look.

**Landed with #1100 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make").
Until #1100 a `mask` set no longhand, so after `mask = …` and
`removeProperty('-webkit-mask')` the two longhands read empty, which is
the browser's answer, by accident: nothing had been removed, and the
`mask` itself was still there. #1100 makes `mask` set its longhands, and
they stay where the removal by the other name does nothing: 8 lines of
the page `mm` are lost (`maskImage` and `maskRepeat`, on an element and
on a rule, for two values), each beside the lines that show `main`
keeping the `mask`. The page has 2,861 lines; 958 are mended. The page,
its script and the counts are in the note of 15 December in #1100 that
says it holds.

**Still open:** `-webkit-mask` and its longhands are read, written and
removed as `mask` and its longhands are.
