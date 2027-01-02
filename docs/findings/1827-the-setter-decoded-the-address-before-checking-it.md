# The setter decoded a url's escapes before asking whether the url was a bad token, so it refused good addresses

**Finding 1827.** Measured on Chromium 158.0.0 with `tools/watch/chrome.sh` and on this engine with
`build/litebird --run-script`, on `main` `6fe8e8b`. The phase doc has the rule, the table and the fix.

**What was wrong.** `style.setProperty('content', 'url(https://a.test/a\ b.png)')` set nothing: the
declaration was absent, `x.style.getPropertyValue('content')` empty and `getComputedStyle(x).content`
`normal`, where Chromium keeps the declaration (`url("https://a.test/a b.png")`) and computes
`url("https://a.test/a%20b.png")`. The same held for `background-image`, `cursor`, `mask-image` and
`list-style-image`, and for any escape that decodes to a delimiter — `\28 ` and `\"` as well as `\ `. An
escaped dot was accepted, and an escape outside a url (`color: \72 ed` → `red`) was accepted, which is what
made the shape of the defect visible: only escapes *inside an address* that decode to a character the token
rules treat as a terminator went missing.

The `style` attribute and a rule never lost any of them, so this was one door of four.

**Where it came from.** `git log -S` on the setter's decode (`git fetch --deepen=800`) names **`7694a749c`**,
8 December 2026, "decode escapes in both declaration tokenisers": the setter learned to decode a value's
escapes as CSS Syntax 3 §4.3.8 asks, and it decoded the whole value with `css_decode_escapes`, which knows
nothing about a url token. That was harmless while nothing refused a bad url token; the check arrived later
(Phase 1656, `#1656`), and from then on the decode fed it a value that had been made bad by the decode
itself. The stylesheet's parse had always decoded outside a url (`css_decode_escapes_outside_urls` existed for
it), so the two tokenisers disagreed about the same text.

**What the finding does not say.** It is not a claim about the token rules: a url token that holds an
*unescaped* space, quote or parenthesis is still a bad token and is still refused at every door (Phase 1752),
and the computed serialization of an escaped address was already right (Phases 1056 and 1760) — this phase
changes only whether the setter keeps the declaration it is given.
