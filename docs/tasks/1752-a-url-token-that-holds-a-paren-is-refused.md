# A url token that holds a parenthesis ends the declaration that holds it

**Found while measuring Phase 1555** ([phase](../phases/1555-a-var-reference-is-found-by-its-token.md),
[finding](../findings/1514-a-var-argument-list-was-stored-verbatim.md)). The finding's last
draft said the substitution scanner was the whole of what was left, and that
`--x: url(var(--y))` was held by nothing because the oracles split. It was measured wrong:
the trial page #1613 put in the tree reported nine of its 296 lines apart from Chromium
158.0.8127.0 on the landed tree, five of them that shape, and
`tools/computed/1752-bad-url-token-probe.py`, which asks 45 shapes at 8 doors of jsdom
31.0.0, Chromium 158 and this engine, found **116 of 346 graded reads where both references
agree and this engine differs** (measured on main `6ac3139`, re-measured the same at the base of
this re-land `02d7671ad5`, and **64** at `9552f6f50`, the head main had reached when this branch
merged it in — main closed fifty-two of those reads on its own while the row stood reverted). They agree because a url token that is bad takes its declaration
with it.

**This row is a re-land.** It was first landed as #1656 and reverted from main with #1691’s lot in
`3cd387b45`, which restored `74a938c` because a watch pull request had carried an unlanded control
lot into main and the Sanitizers lane reported a heap-use-after-free in suite 1516 — a suite this
row does not touch. The code is the same row, brought back onto the tree main is now, and the wide
instrument below is what came of asking it once more.

**Done by Phase 1752.** CSS Syntax 3 §4.3.6 makes an unquoted `url(` whose text holds a `(`,
a quote, or whitespace followed by anything but `)` a **bad url token**, §4.3.7 consumes its
remnants to the next `)` — which is then reconsumed, so it closes whatever the url stood in —
or to the end of the input, and §5.4.1 gives no `<declaration-value>` to a declaration that
holds such a token: it is in the list of tokens a declaration value may not contain, so a bad
url ends its declaration whatever stands after it. Three things follow and all three are in the
tree:

* `css_holds_bad_url_token` (`include/litebird/css/CssText.hpp`) is the question, asked with
  the tokenizer's own `css_opens_ident`, `css_consume_ident`, `css_consume_number`,
  `css_consume_escape` and `css_url_token_end`, so `\75 rl(a(b)` is a url, `@url(a(b))` and
  `#url(a(b))` are an at-keyword and a hash with a block, `url("a(b")` holds no bad token, and
  `func(url(a(b)))` is still read. What makes the answer is §4.3.6's list and nothing else:
  `url(a b`, `url(a(b)` and `url(a; color: red` hold one of its characters and are refused
  wherever they are written, while `url(a`, `url(a.png` and `url("a.png` reach the end of the
  input with nothing of the kind, close as `<url-token>`s, and are values — as both references
  make them, and as
  `tests/suites/1136-a-mask-image-that-is-no-image-is-refused.cpp` has recorded of `url(a.png`
  and `url("a.png` since Phase 1136.
  (A draft of this row refused on the closer the remnant left behind instead, which is not what
  §5.4.1 says, and got both sides wrong. The phase document tells it.) Four doors ask it:
  `CssParser::parse_declaration`,
  `CssParser::supports_declaration`, the style-attribute and `cssText` list door and the
  `setProperty` door in `src/js/DomStyleBindings.cpp`.
* `css_url_token_end` read a backslash as two characters, so the digits of a hex escape and
  the whitespace that ends them were the url's own text: `url(a\28 b)` looked like whitespace
  before a `b` and came out bad. It consumes the escape with `css_consume_escape` now, and
  `url(a\28 b)` and `url(a\)b)` are values, which is what both references make of them.
* The two scanners that find where a declaration ends counted a `(` inside an unquoted url as
  a frame of the value's own, so the `;` after `--x: var(--nope, url(a(b))` was read inside
  the call and the declaration written after it was lost with it. They ask
  `css_ends_in_url_function` — the ident test of §4.3.6, with the at-keyword, the hash and the
  escape set apart — and the remnant's `)` closes the outer frame as well. That half was the
  larger half: it is why `--x: url(a(b); color: red` is two declarations and not one.

After it, **2 reads of 346** are left where the references agree, and the 23 where they split
are the same 23 as before, so nothing was lost. `make diff-vars` (2,981 graded answers),
`make diff-style-api` (4,403) and `make diff-declarations` (6,017) all run 0 disagreements
with their ledgers exact, and **no corpus case and no ledger line was written by this row** —
the references' answers were already recorded there, which is the check that the refusal
follows an agreement instead of inventing one.

## The wide door instrument

`tools/computed/1752-bad-url-token-wide-doors-probe.py` asks the same shapes of fourteen doors
instead of the row’s eight — it adds the `@media` rule door and its own computed read, the
`@keyframes` door and the `@supports` rule door, which the row’s instrument never asked, and the
`--only`, `--binary`, `--jsdom` and `--reference` voices, which jsdom 31.0.0 does not keep and
which the references split on. It was written because this row was reverted once and re-landed,
and a row has to say what it still leaves the engines disagreeing on before another claim is filed
into the same ground. Run `make -j2 all` first; without a binary every read comes out DEAD and the
tool still prints a total.

Measured three times, at each tree this branch has stood on:

| Instrument | main `02d7671ad5`, cut | main `9552f6f50`, merged | with this row's code on the merge |
| --- | --- | --- | --- |
| row's own, 45 shapes at 8 doors, 346 reads | 116 disagreeing, 23 split by references | 64 disagreeing, 23 split | 2 disagreeing, 23 split |
| wide, 25 shapes at 14 doors, 350 reads | 146 disagreeing, 57 split | 62 disagreeing, 57 split | 20 disagreeing, 57 split |

The row's code mends 122 of the wide instrument's 146 at the cut and 42 of its 62 at the merge, and
opens none at either: `comm` between the two lists of disagreeing reads found no key the row added.
The 23 splits the row's own instrument reports are the same 23 before and after it, so nothing is
lost at the doors it does ask. Main closed four of the wide instrument's reads while this row stood
reverted — Phase 1721's url scan, which is why the branch merges it and says so below — so what is
left to mend is twenty reads in three families, not twenty-four in four.

**Still open — twenty agreement gaps the wide instrument measured on the merged tree
(`scratch/wide1752-merged.txt` against `scratch/wide1752-mergedbase.txt`), in three families of door:**

| Door | Reads | What the instrument printed |
| --- | --- | --- |
| a declaration inside a `@keyframes` block | 8 | ours `urla b`, `urlab`, `var--y`, `calcvar--y`, `rgb1, 1` where both references read `''`, and ours `''` where the references read `url(a\28 b)`, `url("a(b")`, `url("a}}")` — at `url-ws-eof`, `url-paren-eof`, `url-escape`, `url-quoted`, `var-eof`, `calc-eof`, `func-eof`, `mask-eof` |
| the `CSS.supports(property, value)` function | 7 | ours `true` where the references say `false` for `mask-image`, `background-image`, `list-style-image` with `url(a(b)` and for `image-set(url(a.png) 1x`; ours `false` where they say `true` for `mask-image: url(a`, `margin-top: var(--y`, `margin-top: calc(var(--y` |
| an unclosed call at the end of the input | 5 | ours `2` against `3` for `getPropertyValue().length` and ours `0px` against `5px` computed, at `margin-top: var(--y`, at `margin-top: calc(var(--y`, and `--x: var(--y` read computed |

The last family is the shape the trial page still reports: both references keep an unclosed `var(`
at the end of a **regular** property's value and substitute the name, and this engine drops it; the
place that knows the shape is #997's EOF recovery (`eof_length_math_property` and
`unclosed_calc_source` in `src/js/DomStyleBindings.cpp`), which covers `calc(` and the math functions
and no call of any other name; and the value the references would store is itself a split — jsdom
writes `var(--y)`, Chromium `var(--y` — so the mending can only be graded on the count and the
computed read. `--x: var(--y` at a custom property is already kept, and `setProperty` on an unclosed
call stands in the 23 splits with `width: url(20px)`, which jsdom leaves `auto` and Blink makes
`784px`.

The first family is not url parsing at all: a declaration inside a `@keyframes` block never reaches
`CssParser::parse_declaration`, so none of this row's doors, and no door of the two rows before it,
can reach it. The second is a door that answers from another reader: at the `@supports` **rule** door,
which is `CssParser::supports_declaration`, this row's fix reads as both references do — the wide
instrument puts no gap there — so it is `CSS.supports()` that needs the same question asked of it.
The four reads this row left open at the cut and main closed meanwhile were the rule-body ones:
`mask-eof` at the sheet read, at the rule's own `cssText`, and inside `@media` and `@supports`, where
an unterminated url used to swallow its rule's `}`; Phase 1721's url scan is what mended them, and
this branch merges that scan with this row's mark in the same three scans.

**Mended in Phase 1784**
([phase](../phases/1784-css-supports-asks-the-declaration-question.md),
[finding](../findings/1784-the-function-door-answered-from-another-validator.md)):
the whole second family above, the seven `CSS.supports(property, value)` reads.
`declaration_is_accepted` (`src/js/DomStyleBindings.cpp`), the validator the
function door installs as `g_declaration_validator`, now asks
`css_holds_bad_url_token` and recovers the `)` frames that EOF supplies for an
unclosed `(` before it reads the grammars, so the two feature-query doors
answer from the same declaration. Asking it showed that the one-argument
condition's `supports_clean_condition` (`src/css/CssParser.cpp`) turned a
comment inside an unquoted url into a space, making `url(a/*q*/b)` a bad
`url(a b)` before the validator saw it; it now copies the url token whole, as
`strip_css_comments` does at the two-argument door, which is the §4.3.6 answer
suite 1204 pinned at the other doors. `CSS.supports('mask-image','url(a(b))')` is
false as both references have it, `CSS.supports('margin-top','var(--y')` is
true, and `width: calc(1px + )` stays false. The wide instrument's 20
agreeing-but-different reads fall to **13** on the same 350 reads, with the
same 57 splits; a `set` difference of the two lists found no key added and
exactly seven removed, all at `:supports`. The suite holds 34 answers of
Chromium 158.0.0 read before the change, one per wide-instrument shape of that
door plus nine controls, and fails on `main` with those seven rows. What is
still open is the other two families of the table: eight reads inside
`@keyframes` blocks and five EOF reads of a regular property's `var(`.

**Mended in Phase 1805**
([phase](../phases/1805-an-unclosed-var-at-eof-is-a-declaration.md),
[finding](../findings/1805-the-eof-recovery-knew-only-math-calls.md)): the
whole third family, the five EOF reads of an unclosed call at the end of the
input. `close_eof_parens` and `eof_var_recovery` in
`src/js/DomStyleBindings.cpp` append the `)` frames CSS Syntax 3 §4.3.7 says
EOF consumes, but only when the innermost frame is a `var(` call, the text has
no escape and the closed value still names something to substitute;
`normalize_value` hands them to the grammars while keeping the authored text
(Chromium's `var(--y`), and `substitute_vars` substitutes the closed token
stream. The boundary is what suites 865, 998 and 1204 pin: `var()`,
`calc(var(--u) !important` and an escaped delimiter are not recovered. The
wide instrument's 20 gaps fall to **8** — only the eight `@keyframes` reads
that #1793 owns — with the same 57 splits, and the row's own 346-read
instrument goes from 2 to **0** (`unclosed-mt:cx` and `:len`). `make
diff-vars`, `diff-style-api` and `diff-declarations` stay exact; the suite
holds 37 answers of Chromium 158 read before the change and fails on `main`
with 14 rows. Where the references split on the stored text, nothing is
graded: this engine holds Chromium's `var(--y`, and at `calc-eof:cx` it now
holds jsdom's `calc(5px)` against Chromium's `calc(5px`.

This row is *not* the substitution scanner — Phase 1555 is that, landed.

## Files

`include/litebird/css/CssText.hpp` (`css_holds_bad_url_token`, `css_ends_in_url_function`,
`css_url_token_end`), `src/css/CssParser.cpp` (`parse_declaration`, `supports_declaration`),
`src/js/DomStyleBindings.cpp` (the list door, the `setProperty` door, the rule-body scanner),
`tests/suites/1752-a-url-token-that-holds-a-paren-is-refused.cpp`,
`tools/computed/1752-bad-url-token-probe.py`, `tools/computed/1752-bad-url-token-page.py`,
`tests/computed/1752-bad-url-token.html`, `tests/computed/1752-bad-url-token.js`

## Described in

CSS Syntax 3 §4.3.6 (the url token and what makes it bad), §4.3.7 (a function token, and a bad
url token's remnants), §4.3.8 (an escape is one character of the token it stands in) and §5.4.1
(a `<declaration-value>` holds no closer that closes nothing); CSS Variables 1 §3;
[Phase 1752](../phases/1752-a-url-token-that-holds-a-paren-is-refused.md);
[finding 1514](../findings/1514-a-var-argument-list-was-stored-verbatim.md) and its own
[finding 1752](../findings/1752-a-bad-url-token-ended-no-declaration.md).

## Note

Ask the probe before the trial: it is the only one of the two that asks jsdom, and the trial's
browser voice is one engine, so a difference it reports alone may be a disagreement between the
references rather than a wrong answer.

```
python3 tools/computed/1752-bad-url-token-probe.py
python3 tools/computed/1752-bad-url-token-page.py
WATCH_STATE=/tmp/watch TRY_LOT=build/litebird bash tools/watch/try.sh --cases ': ' tests/computed/1752-bad-url-token
```

Measured on main's head `9552f6f50`, which this branch merges, Chromium 158.0.8127.0 the voice:
**346 lines, differ from the browser main 69, with it 5; mended 64, LOST 0**; 45 cases read whole,
main 21, with it 44, **LOST 0**. At the head this re-land was cut from (`02d7671ad5`) the same two
runs said 119 → 5, mended 114, and 23 → 44, both LOST 0 — main closed fifty of those lines
while the row stood reverted. The five lines left are one shape, `margin-top: var(--y` unclosed at
the end of an attribute, in the table above. The 1555 page re-run says main 7, with it 5, mended 2,
LOST 0 (at the cut head it was 9 → 5, mended 4, LOST 0).

`tools/watch/try.sh` needs main's binary at `$WATCH_STATE/pm/litebird`
(`git worktree add --detach /tmp/m origin/main`, built once) and Chromium, which
`tools/watch/chrome.sh` installs into `build/reference` the first time it runs.
