# The declaration door refuses a `url()` token that holds an escape, where Chromium accepts it

**Done in Phase 1827** ([phase](../phases/1827-an-escaped-url-address-survives-the-setter.md),
[finding](../findings/1827-the-setter-decoded-the-address-before-checking-it.md)): `set_value`
decoded a declaration's escapes for the whole value before asking whether it held a
`<bad-url-token>`, so `url(a\ b.png)` became a url with a raw space and was refused; it now decodes
outside a url only, and all five url properties measured keep the declaration and compute
Chromium's answer. What the row asked for, and what the phase left, is as below.

**Found by Phase 1760** while mending its sendback from the 09:00 lot of 31 December 2026: the lot's combined
tree failed `tests/suites/1760-content-url-escaping.cpp` at its first assertion, and the cause is not that
phase but this one. Measured on `main` at `e2a0fe6c2` — which holds Phase 1752 (`6e49c0458`) — against
Chromium 158.0.0, with a page holding one `<div id="x">` and the engine's own `build/litebird --run-script`.

`style.setProperty` on the element, then `x.style.getPropertyValue('content')` and `getComputedStyle(x).content`:

| the declaration written | Chromium 158 | here |
| :--- | :--- | :--- |
| `content: url(https://a.test/a\ b.png)` | declared `url("https://a.test/a b.png")`, computed `url("https://a.test/a%20b.png")` | dropped: declared empty, computed `normal` |
| `content: url(https://a.test/a\28 b.png)` | declared `url("https://a.test/a(b.png")`, computed `url("https://a.test/a(b.png")` | dropped |
| `content: url("https://a.test/a\"b.png")` | `url("https://a.test/a%22b.png")` computed | same (a quoted string is not this defect) |
| the same two declarations in a `style` attribute | as above | declared `url("https://a.test/a b.png")` and `url("https://a.test/a(b.png")`, computed `%20` and `a(b.png` — Chromium's answers |

So the `style`-attribute door keeps the declaration and the computed value is right; only `setProperty` drops
it. A url-token may hold an escaped space, parenthesis or quote (CSS Syntax 3 §4.3.6: an escape is part of
the token, and only an *unescaped* space, quote or parenthesis ends it), so dropping the declaration is
wrong.

**Where it came from.** Phase 1752 taught the declaration doors to refuse a url-token that holds a
parenthesis — `url(a(b.png)` ends the declaration, as Chromium does — and the new scan treats a backslash as
the end of the token instead of as the start of an escape. `content`'s own grammar is not the only door
involved: the same scan gates every property whose value may hold a `url()`.

**Why it is not Phase 1760's to fix.** Phase 1760 is the computed serialization: what a `url()` computes to
once a declaration exists. This is the declaration's grammar, it was introduced by another phase, and it wants
that phase's own oracle — Chromium's answers for escapes at each of the four doors, not only `content`'s.
Phase 1760's suite therefore reads its two escaped-token rows through the `style` attribute, where the
declaration survives, and asserts the computed answer, which is the same either way.

**What a fix should leave alone.** The Phase 1752 behaviour that *is* right: `url(a(b.png)` (unescaped
parenthesis) ends the declaration at all four doors, and `url("a(b.png")` does not. The distinction is
escaped versus unescaped, not whether a backslash is present.
