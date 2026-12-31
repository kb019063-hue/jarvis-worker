# Phase 1784: `CSS.supports` asks the declaration question

The second still-open family of
[task 1752](../tasks/1752-a-url-token-that-holds-a-paren-is-refused.md): its
wide door instrument measured 20 reads where jsdom 31.0.0 and Chromium 158
agree and this engine differs, seven at the `CSS.supports(P, W)` door. The
task says of them: "at the `@supports` **rule** door ... this row's fix reads as
both references do — the wide instrument puts no gap there — so it is
`CSS.supports()` that needs the same question asked of it". It is recorded as
[finding 1784](../findings/1784-the-function-door-answered-from-another-validator.md).

## What was missing

`CssParser::supports_declaration_text` takes the two-argument form to
`CssParser::supports_declaration`, which hands the declaration to
`g_declaration_validator`. That hook is `declaration_is_accepted` in
`src/js/DomStyleBindings.cpp`, installed at startup by
`DeclarationValidatorInstaller`. Its bracket-closure check rejected any value
whose `(` frames were not closed by the text itself, and it did not ask
`css_holds_bad_url_token`. So:

- `CSS.supports('mask-image', 'url(a(b))')`, and the same shape on
  `background-image` and `list-style-image`, answered true where both
  references say false;
- `CSS.supports('mask-image', 'image-set(url(a.png) 1x')`,
  `CSS.supports('mask-image', 'url(a')`,
  `CSS.supports('margin-top', 'var(--y')` and
  `CSS.supports('margin-top', 'calc(var(--y')` answered false where both
  references say true.

The `@supports` rule door was already right, by way of
`CssParser::parse_declaration`: CSS Syntax 3 §4.3.6 makes the first shape a
bad url token and §5.4.1 gives no `<declaration-value>` to a declaration that
holds one; §4.3.7 consumes an unclosed `(` as a function token whose block EOF
closes, and §4.3.6 does the same for `url(`.

## What this phase did

`declaration_is_accepted` now asks the two questions the rule door asks, on the
string the browser's feature query is given:

- `css_holds_bad_url_token(value)` refuses a bad url token before anything
  else is asked, so the three `url(a(b))` rows are false;
- the bracket scan still refuses a closer that closes nothing and any
  unbalanced `[`, `{` or quote, but **appends as many `)` as the open `(` frames
  EOF would close**, and the recovered `text` is what the math-operand check,
  the `attr()` look-up and `Block::set` all read. `url(a` is `url(a)`,
  `var(--y` is `var(--y)`, `calc(var(--y` is `calc(var(--y))`, and
  `image-set(url(a.png) 1x` closes both its frames. A CSSOM value has no
  sheet's `}` or `;` after it, so no other end-of-input recovery is guessed
  at.

`Block::set` remains the property-grammar answer, and the custom-property
cases still take `supports_declaration`'s own short path before the validator.
`CSS.supports('width','calc(1px + )')` stays false, as the browser has it,
because the operand check still refuses a trailing operator.

**One more reader of the same value.** Asking the bad-url question made the
one-argument condition's cleaner visible: `supports_clean_condition`
(`src/css/CssParser.cpp`) turned a comment inside an unquoted url into a space,
so `(display: var(--x, url(a/*q*/b)))` reached the validator as
`var(--x, url(a b))` — a bad url token — and the declaration was refused. The
tokenizer's §4.3.6 says that comment is *content of the url token*, not a
comment of the condition; Chromium 158 holds the condition, and suite 1204
already pinned it at the rule and two-argument doors. `supports_clean_condition`
now copies an unquoted `url(` token whole (the ident test is
`css_ends_in_url_function`), as `strip_css_comments` has done for the
two-argument door since Phase 1204. No balance pre-check, boolean splitter,
sheet reader or scanner changed; this is the same declaration question, asked
of the text the syntax made rather than of a space that stood in for a comment.

## How it was verified

**`tests/suites/1784-css-supports-asks-the-declaration-question.cpp`**: the 25
shapes of the wide instrument's `supports` door plus nine controls (34 cases),
and 28 one-argument condition shapes around comments, escapes, booleans and bad
urls. Every expected answer is a line of Chromium 158.0.0's own output read on
31 December 2026 through `tools/watch/chrome.sh`. Both scripts ran by
`build/litebird --run-script` on `main` and on this phase's tree; each prints
the index and text of every case whose answer differs. On `main` the first
fails with seven rows (the seven keys of the wide instrument) and the second
with four url-comment conditions; with the phase they answer `ok 34` and
`ok 28`. Suite 1204, 1528, 922, 1007, 1752 and 1136 pass. `make -j2 all` and
`make -j2 suite
SUITE=tests/suites/1784-css-supports-asks-the-declaration-question.cpp` pass;
`python3 tools/ci/check_docs.py`, `check_numbers.py`, `check_suites.py` and
`tools/docs_relative_links.py --check` report no failures.

The wide probe was run before and after the change on the same tree:

```
main  2ad04f9a0: 25 shapes, 14 doors, 350 reads; 20 DIFF BOTH, 57 SPLIT
phase 1784:     25 shapes, 14 doors, 350 reads; 13 DIFF BOTH, 57 SPLIT
```

`set` difference of the two lists: **seven keys removed, none added**, every
one at `:supports`. The 13 gaps left are the eight `@keyframes` reads and the
five EOF reads of the task's other two families. `mask-paren:supports`,
`mask-eof:supports`, `mask-image-set:supports`, `bg-paren:supports`,
`list-paren:supports`, `mt-var-eof:supports` and `mt-calc-eof:supports` are
the exact seven that moved. The row's own instrument (45 shapes, 346 graded
reads) still reports 2 disagreements and 23 splits, and `make diff-vars`
(2,981 answers), `make diff-style-api` (4,403) and `make diff-declarations`
(6,017) each run with 0 disagreements and an exact ledger, so the validator's
word moved no graded answer at the doors this phase does not own.

## Not in this phase

- The `@keyframes` declaration parser, whose eight reads never reach
  `parse_declaration` and need no validator at all.
- #997's EOF recovery for a regular property's `var(`, where jsdom and
  Chromium already split on the stored value.
- The two-argument form's `!important` handling and the one-argument condition
  form's `supports_raw_balanced` pre-check, which are separate doors; neither
  is graded by this row. An unclosed call in a condition is still refused
  before the validator is reached, as Chromium holds it.
