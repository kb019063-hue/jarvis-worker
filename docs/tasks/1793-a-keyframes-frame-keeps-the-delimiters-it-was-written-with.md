# A keyframes frame keeps the delimiters it was written with

**Found while measuring Phase 1752** ([phase](../phases/1752-a-url-token-that-holds-a-paren-is-refused.md),
[finding](../findings/1752-a-bad-url-token-ended-no-declaration.md)). That row ended with twenty
graded reads of its wide instrument where jsdom 31.0.0 and Chromium 158.0.8127.0 agree and this engine
differs, and it wrote of eight of them that they are "declarations inside a `@keyframes` block, which
is tokenized by nothing in this tree and so is outside every door the row has". That is the shape the
eight showed in one family; asked as a family of its own, with the keyframe object model's doors and
the write doors beside them, it is **102 of 396 graded reads** — `scratch/kf1793-base-final.txt` is
that measurement, taken with this row's instrument against main's head `2ad04f9`.

**Done by Phase 1793.** CSS Syntax 3 §4.3.1 hands a `{`, a `(` and a `[` to whoever reads the tokens,
§4.3.4 keeps them as text inside a string, §4.3.3 makes a comment no delimiter, and §4.3.8 makes an
escape one character of the token it stands in. What the block those characters sit in then means is
§5.4.2's, which counts the nest wherever a declaration list is consumed, and §5.4.1's, which is
Phase 1752's rule about a bad url token. Three things follow and all three are in the tree:

* `parse_keyframe_blocks` (`src/js/DomStyleBindings.cpp`) cuts a frame's block with the same
  reader a style rule's block is cut with: a quote opens a string whose delimiters are text of the
  token it stands in, a comment inside an unquoted `url(` is that token's own text and is copied, an
  escape is one character, and every `{`, `(` and `[` that is a delimiter is pushed **and** written —
  so the text `parse_declarations` receives is the sheet's. A frame whose block never closes keeps
  the rest of the sheet as its source, token boundaries and all, as the rule reader has since #1007.
* The same reader counts a `(` inside an unquoted `url(` as the first character of a bad url token
  rather than as a frame of the value's own, and lets the `)` that ends the remnant close the frame
  the url stood in (§4.3.6, §4.3.7). That is what `--x: url("a(b")`, `--x: url(a(b)` and
  `--x: url(a{b)` did to the frame after them: it was gone, `cssRules.length` 1 against 2, and the
  `50% { top: 3px }` with it. Phase 1721 read the same character from the other side.
* `StyleState::store` re-reads a rule's block through `parse_inline_declaration_list` — the door the
  `style` attribute, a `cssText` write and `setProperty` use — instead of the sheet's own
  `parse_declarations`. Four of the 102 reads are this and not the frame scanner, and they are the
  only ones left when the scanner alone is fixed: `block:write`, `block:rewrote`, `bracket:write`,
  `bracket:rewrote`, where a written `{a; top: 7px}` came back as `{a` and the rule serialised
  `#w3 { --k: 1px; --x: {a; }`.

## The instrument

`tools/computed/1793-keyframe-frame-delimiters-probe.py` asks 22 values that hold a delimiter —
`url(a`, `url(a(b`, `url(a(b)`, `url(a{b)`, `url("a(b")`, `url(a\28 b)`, `url(a/*q*/b)`,
`url(a; color: red`, `{a; top: 7px}`, `[a; b]`, `"a;b"`, `var(--y`, `calc(var(--y`, `rgb(1, 1`,
`image-set(url(a.png) 1x`, `url(a b)`, `url(a(b))`, `url("a.png`, `5px`,
`url(a(b)) !important`, and the last three at a regular property, `mask-image` and `margin-top` — at
18 doors: the frame's `getPropertyValue`, `length` and `cssText`, the frame's own rule text, the
`@keyframes` rule's `cssText`, how many frames survive, whether the declaration after the value
survives, whether the frame after it does, the value written with `style.setProperty` on the frame,
the value appended with `appendRule`, the whole sheet inside an `@media` rule and its frame count,
and the same text written and read at the three doors that are not the keyframe model's — a style
rule's `CSSStyleDeclaration` (`getPropertyValue`, `length`, the write, and the rule text after it)
and a `style` attribute's `length`. The last six doors are why the row is not eight reads: a value
that reads right at the sheet is not promised to read right at the write.

22 × 18 = 396 graded reads. At main's head `2ad04f9`: **102** where both references agree and this
engine differs, **75** where the references split, 0 unanswered. With this row: **0** and **75**,
the same seventy-five by door and by shape, 0 unanswered. `tools/computed/1752-bad-url-token-probe.py`
is unchanged at 2 of 346 and its 23 splits; `tools/computed/1752-bad-url-token-wide-doors-probe.py`
is at 12 of 350, where it was 20 at that row's head — the eight keyframe reads it counted are gone
and nothing new appeared, and the twelve are its own two open families.

## Still open

The seventy-five splits are two questions. Forty-four are a `@keyframes` rule's own `cssText`:
Chromium 158 writes `@keyframes k { \n  0% { --x: 5px; color: red; }\n}` — a space after the brace and
each frame indented — and jsdom 31.0.0 writes `@keyframes k {\n0% { --x: 5px; color: red; }\n}`. This
engine follows Chromium, at every shape, which is why the pair repeats 22 times at `ruletext` and 22
at `frewrote`. The rest are #997's EOF recovery seen from a write door: `--x: var(--y` written with
`setProperty` reads back `var(--y)` in jsdom and `var(--y` in Chromium, and this engine answers
`|0` — it stores nothing, which is neither of them. `var-eof:write`, `mt-var-eof:write`,
`mt-var-eof:rulewrite`, `mt-var-eof:elemlen`, `mt-var-eof:rewrote`, `mt-var-eof:frewrote` and
fourteen reads like them are that family, and the row leaves them where #1752 left it. `CSS.supports()`
is a third thing the same measuring found (seven reads of the 1752 wide instrument's twelve);
**#1784** has that task.

## Files

`src/js/DomStyleBindings.cpp` (`parse_keyframe_blocks`, `StyleState::store`),
`tests/suites/1793-a-keyframes-frame-keeps-the-delimiters-it-was-written-with.cpp`,
`tools/computed/1793-keyframe-frame-delimiters-probe.py`,
`tools/computed/1793-keyframe-frame-delimiters-page.py`,
`tests/computed/1793-keyframe-frame-delimiters.html`,
`tests/computed/1793-keyframe-frame-delimiters.js`

## Described in

CSS Syntax 3 §4.3.1 (a `{`, a `(` and a `[` are the reader's), §4.3.3 (a comment is whitespace
between tokens and text inside a url token), §4.3.4 (a string keeps what its quotes hold), §4.3.6 and
§4.3.7 (the bad url token and its remnants), §4.3.8 (an escape is one character), §5.4.1 (what a
`<declaration-value>` may not hold) and §5.4.2 (a declaration list counts its nest wherever it is
consumed); [Phase 1793](../phases/1793-a-keyframes-frame-keeps-the-delimiters-it-was-written-with.md)
and its [finding 1793](../findings/1793-a-keyframes-frame-was-handed-a-text-with-its-delimiters-removed.md);
[finding 1752](../findings/1752-a-bad-url-token-ended-no-declaration.md), whose "still open" list this
row is; Phase 1721 for the `(` inside a url token, and #1007 for a block that never closes.

## Note

Ask the probe before the trial: the trial's browser voice is Chromium alone, so a line it reports
apart may be one of the seventy-five where jsdom and Chromium disagree rather than a wrong answer.

```
python3 tools/computed/1793-keyframe-frame-delimiters-probe.py
python3 tools/computed/1793-keyframe-frame-delimiters-page.py
WATCH_STATE=/tmp/watch TRY_LOT=build/litebird bash tools/watch/try.sh --cases ': ' tests/computed/1793-keyframe-frame-delimiters
```

On this branch's head, with main's binary at `$WATCH_STATE/pm/litebird` built from `2ad04f9` and
Chromium 158.0.8127.0 the voice: **396 lines, differ from the browser main 139, with it 20; mended
119, LOST 0**; 22 cases read whole, main 6, with it 16, **LOST 0**. The twenty lines left are the
write doors of the EOF family of the section above — `setProperty` and the rule text after it — and
not one is a sheet's reading of a frame. The two pages already in the tree were
run again and lost nothing: `tests/computed/1555-var-token` says main 5, with it 5, mended 0, LOST 0
(37 cases, 35 both); `tests/computed/1752-bad-url-token` says main 5, with it 5, mended 0, LOST 0
(45 cases, 44 both).

`tools/watch/try.sh` needs main's binary at `$WATCH_STATE/pm/litebird` (`git worktree add --detach
/tmp/m origin/main`, built once) and Chromium, which `tools/watch/chrome.sh` installs into
`build/reference` the first time it runs. The row's lanes are `make diff-vars diff-style-api
diff-declarations diff-computed diff-rules diff-selectors`, all of them 0 disagreements, 0 unanswered
and a ledger that did not grow.
