# A bad url token ended no declaration

**Finding 1752.** `el.setAttribute('style', '--y:5px; --x:url(a b)')` gave this engine four
answers where jsdom 31.0.0 and Chromium 158.0.8127.0 gave one. `getPropertyValue('--x')` was
`url(a b)` and the references return the empty string; `style.length` was `3` and they say `2`;
`style.cssText` was `--y: 5px; --z: 7px; --x: url(a b);` and they write the two declarations that
survive; the computed read was `url(a b)` against nothing at all. The same through a `<style>` rule
(`cssRules[0].style`), through `setProperty`, through the priority the call leaves — ours
`url(a b)|important`, theirs `|` — and through what a child inherits.

It is not only the whitespace shape. `tools/computed/1752-bad-url-token-probe.py` asks 45 shapes at
8 doors and `tools/computed/1752-bad-url-token-wide-doors-probe.py` asks 25 shapes at 14 doors, both
of jsdom 31.0.0, Chromium 158.0.8127.0 and this engine; on main's head `9552f6f50` they counted
**64 of 346** and **62 of 350** graded reads where the two references agree and this engine differs,
and at the head this branch was cut from, `02d7671ad5`, 116 and 146. The shapes are the ones
CSS Syntax 3 §4.3.6 calls a **bad url token** — an unquoted `url(` whose text holds a `(`, a quote, or
whitespace followed by anything but `)` — and the answer both references give is §5.4.1's: a
`<declaration-value>` may not hold one, so the declaration is not written, and the token's remnants
run to the next `)` (§4.3.7), which is reconsumed and closes whatever the url stood in. That is why
`--x: url(a(b); color: red` is **two** declarations there and one here, and why the shapes that stay
values — `url(a`, `url(a.png`, `url("a.png`, `url(a)`, `url("a(b")`, `url(a\28 b)`, `url(a;b)` — are
kept by this engine and by both references: they reach the end of the input or close, and hold
nothing of §4.3.6's list.

## Three readings that had to be corrected first

* The draft of this row refused a declaration only when the remnant left a `)` behind. That is not
  §5.4.1, and it got both sides wrong: `url(a; color: red` is refused by the references and kept by
  the draft. It failed CI at `tests/suites/1136-a-mask-image-that-is-no-image-is-refused.cpp:144`,
  which had held `url(a.png` and `url("a.png` as values since Phase 1136 and was right to.
* `css_url_token_end` counted a backslash as two characters, so the digits of a hex escape and the
  whitespace that ends them were read as the url's own text: `url(a\28 b)` looked like whitespace
  before a `b` and came out bad. §4.3.8 makes an escape one character of the token it stands in, and
  with `css_consume_escape` in its place both references and this engine call it a value.
* The two scanners that find where a declaration ends counted a `(` inside an unquoted url as a
  frame of the value's own, so the `;` after `--x: var(--nope, url(a(b))` was read inside the call
  and the declaration written after it was lost with it. Phase 1721 reached the same character from
  the other side — a `(` inside a url is text and opens no frame — and this finding is what the same
  character means for whether the declaration survives.

## What it is still open on

Twenty graded reads of the wide instrument's 350 stay where the references agree and this engine
does not, in three families: eight are declarations inside a `@keyframes` block, which is tokenized
by nothing in this tree and so is outside every door the row has; seven are the
`CSS.supports(property, value)` function, which answers from another reader than
`CssParser::supports_declaration` does; and five are an unclosed call at the end of the input —
`margin-top: var(--y` and `margin-top: calc(var(--y`, `style.length` 2 against 3 and computed `0px`
against `5px`, which is #997's EOF recovery with its `calc(` and no other call's name. The
twenty-three reads the references disagree on are the same before and after this row, and are
recorded rather than fixed. `docs/tasks/1752-a-url-token-that-holds-a-paren-is-refused.md` carries
them with the numbers.

Phase: `docs/phases/1752-a-url-token-that-holds-a-paren-is-refused.md`.
Task: `docs/tasks/1752-a-url-token-that-holds-a-paren-is-refused.md`.
