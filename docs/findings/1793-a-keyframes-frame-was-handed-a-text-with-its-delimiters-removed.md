# A `@keyframes` frame was handed a text with its delimiters removed

**Finding 1793.** `@keyframes k { 0% { --x: {a; top: 7px}; color: red } 50% { top: 3px } }` gave
this engine three declarations where jsdom 31.0.0 and Chromium 158.0.8127.0 give two.
`frame.style.getPropertyValue('--x')` was `a` and they read `{a; top: 7px}`; `style.length` was `3`
and they say `2`; `style.cssText` was `--x: a; top: 7px; color: red;` against
`--x: {a; top: 7px}; color: red;`. The same text appended with `appendRule` and the same block
inside an `@media` rule read the same wrong way. It is not only braces. `--x: url(a(b` came back as
the value `urlab` — the parenthesis simply gone, and a value both references refuse; `--x: url(a\28 b)`
and `--x: url(a/*q*/b)` came back as nothing at all, refused as bad urls when the escape is one
character of the token (§4.3.8) and the comment is the token's own text; and `--x: url("a(b")` and
`--x: url(a(b)` took the frame after them with them, so `keyframesRule.cssRules.length` was `1`
against `2` and there was no `50%` left to read.

`tools/computed/1793-keyframe-frame-delimiters-probe.py` asks 22 shapes at 18 doors of jsdom 31.0.0,
Chromium 158.0.8127.0 and this engine — 396 graded reads — and on main's head `2ad04f9` it counted
**102 of them where the two references agree and this engine differs**. The reason is one line of
arithmetic: `parse_keyframe_blocks` counted a frame's `{`, `(` and `[` to find where the frame ends,
and then did not put them in the text it handed `parse_declarations`. So the declarations of a frame
were never read from the sheet's text but from a text of this engine's making, in which
`url(a(b))` is `urlab)` and `{a; top: 7px}` is two declarations. Phase 1752 had already landed the
rule that says what each of those texts means — §4.3.6's bad url token ends the declaration that
holds it, §5.4.1 refusing the value — and that rule cannot be applied to a text from which the
characters that decide it have been deleted.

## Two readers, not one

Four of the 102 reads are not the frame scanner's fault, and they are the only ones the
scanner fix leaves behind: `StyleState::store` writes a rule's block
back after a page has changed it, and it re-parsed that block with `parse_declarations` — the sheet's
reader, where a `;` ends a declaration — instead of the reader of the door the write came through.
So `rule.style.setProperty('--x', '{a; top: 7px}')` stored `{a` (ours `{a|1`, both references
`{a; top: 7px}|1`) and the rule serialised `#w3 { --k: 1px; --x: {a; }` where the references write
`#w3 { --k: 1px; --x: {a; top: 7px}; }`. CSS Syntax 3 §5.4.2 counts the nest wherever a declaration
list is consumed, and a declaration list written at a rule's own `CSSStyleDeclaration` is the one the
attribute and `setProperty` use: `parse_inline_declaration_list`, which is what the write door reads
and what `store` must read back.

## What it is still open on

Seventy-five graded reads have the two references disagreeing with each other, the same seventy-five
before this row and after it. Forty-four of them are one question, a `@keyframes` rule's own
`cssText`: Chromium 158 writes each frame on its own line, indented, and jsdom 31.0.0 writes the same
rules unindented; this engine follows Chromium, and `docs/tasks/1793-a-keyframes-frame-keeps-the-delimiters-it-was-written-with.md`
records the pair. The rest are the same EOF question #1752 left open, seen from a write door:
`var(--y` written through `setProperty` reads back `var(--y)` in jsdom and `var(--y` in Chromium, and
this engine stores nothing — its answer is neither of theirs, and #997's EOF recovery is where that is
mended. The trial page this row adds says the same counts in a browser: 396 lines, main differing
from Chromium on 139 of them and the row on 20, **119 mended and none lost**. The twenty lines left
are all write doors of the `var(`/`calc(`/`rgb(`-at-end-of-input family, and not one is a sheet's
reading of a frame.

`docs/tasks/1752-a-url-token-that-holds-a-paren-is-refused.md` listed "eight declarations inside a
`@keyframes` block, which is tokenized by nothing in this tree" among the twenty remaining agreement
gaps of its wide instrument. It was the visible edge of this:
`tools/computed/1752-bad-url-token-wide-doors-probe.py` finds 12 of its 350 reads where both
references agree and this engine differs on this row's head, where main's `2ad04f9` shows 20: the
eight that differ are eight `:keyframe` doors — `calc-eof`, `func-eof`, `mask-eof`, `url-escape`,
`url-paren-eof`, `url-quoted`, `url-ws-eof` and `var-eof`, the eight #1752 named — and the twelve that
stay are its two other families, seven `CSS.supports()` reads (which **#1784** has) and five unclosed
calls at the end of the input. Nothing new appears.

Phase: `docs/phases/1793-a-keyframes-frame-keeps-the-delimiters-it-was-written-with.md`.
Task: `docs/tasks/1793-a-keyframes-frame-keeps-the-delimiters-it-was-written-with.md`.
