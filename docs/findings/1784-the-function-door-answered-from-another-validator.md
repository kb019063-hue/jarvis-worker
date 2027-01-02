# Finding 1784 — `CSS.supports()` asked a different validator than `@supports`

**Severity:** a feature-query disagreement at one door. The `@supports` **rule**
door, `CssParser::supports_declaration`, has asked whether the declaration's
value holds a bad url token since [Phase 1752](../phases/1752-a-url-token-that-holds-a-paren-is-refused.md),
and the wide door instrument records no agreement gap at it. The
`CSS.supports(property, value)` **function** door answers from
`declaration_is_accepted` in `src/js/DomStyleBindings.cpp`, installed into the
CSS layer as `g_declaration_validator` by `DeclarationValidatorInstaller`. That
validator knew `attr()` substitution, math operands and bracket closure, but
not the bad-url question or the tokenizer's EOF recovery. A page that asked
`CSS.supports` about a rule took the branch the `@supports` rule would not
apply.

The still-open table of
[task 1752](../tasks/1752-a-url-token-that-holds-a-paren-is-refused.md) named
the family: "it is `CSS.supports()` that needs the same question asked of it".
Measured on main `2ad04f9a0` with the same wide instrument
(`tools/computed/1752-bad-url-token-wide-doors-probe.py`, 25 shapes at 14
doors, 350 reads), **20** reads had jsdom 31.0.0 and Chromium 158 in agreement
and this engine apart, **7** of them at the `supports` door:

| written as `CSS.supports(P, W)` | here | both references |
| :--- | :--- | :--- |
| `mask-image`, `url(a(b))` | true | false |
| `background-image`, `url(a(b))` | true | false |
| `list-style-image`, `url(a(b))` | true | false |
| `mask-image`, `image-set(url(a.png) 1x` | false | true |
| `mask-image`, `url(a` | false | true |
| `margin-top`, `var(--y` | false | true |
| `margin-top`, `calc(var(--y` | false | true |

## Cause

CSS Syntax 3 §4.3.6 makes `url(a(b))` a bad url token (an unquoted `(` in its
text), and §5.4.1 gives no `<declaration-value>` to a declaration holding one.
`css_holds_bad_url_token` (`include/litebird/css/CssText.hpp`) asks the
question with the tokenizer's own consumers, and four doors ask it: the sheet's
`parse_declaration`, `supports_declaration`, and the two DOM declaration-list
doors. The validator was not among them, so the first three rows read as
`true`.

The other four are the same syntax on the other side. §4.3.7 consumes an
unclosed `(` as a function token whose block EOF closes, and §4.3.6 does the
same for an unterminated `url(`; a CSSOM value is an input of its own, so both
references recover `url(a` as `url(a)`, `var(--y` as `var(--y)` and
`calc(var(--y` as `calc(var(--y))` before the property grammars are asked.
The validator instead counted the open `(` in its bracket-closure check and
returned false. Its `calc(`-operand check and the `Block::set` grammar then read
`std::string(value)`, that is, the unrecovered text, so no door in this path
saw the value the syntax had made.

## What the measurement showed

All 25 shapes of the wide instrument's `supports` door were asked of Chromium
158.0.0 through `tools/watch/chrome.sh` on 31 December 2026, together with
nine control cases, and the same script was run by `build/litebird
--run-script` on `main` and on this phase's tree. The 34 answers are the
browser's own output and are recorded verbatim in
`tests/suites/1784-css-supports-asks-the-declaration-question.cpp`. On `main`
seven of them differ — exactly the seven keys the wide instrument reports; with
the phase all 34 agree, and the wide instrument's count goes from 20 to **13**
agreeing-but-different reads with **no** new key and the same 57 splits.

Asking the bad-url question also exposed the condition cleaner that stands in
front of the validator: `supports_clean_condition` replaced a comment inside an
unquoted url with a space, so `(display: var(--x, url(a/*q*/b)))` arrived as
`var(--x, url(a b))` and the new check refused a declaration Chromium holds.
§4.3.6 makes that comment content of the url token; 28 condition shapes were
measured against Chromium 158, four of them disagreed on `main` (suite 1204
pins one), and all 28 agree once the cleaner copies the url token whole. That
is the same declaration question at the other argument form, not a new task.

The shapes that are not in this family:
`CSS.supports('color', 'red !important')` is false in Chromium and true here;
that is the two-argument form's priority handling, not the declaration
question. The one-argument condition form with an unclosed call is another door
again (`supports_raw_balanced` rejects it before a validator is reached). Both
are left for their own rows.

## What is still open

The other two families of the task's table stand: eight reads inside
`@keyframes` blocks, which never reach `CssParser::parse_declaration`, and five
EOF reads of a regular property's `var(`, whose stored value is itself a split
between jsdom and Chromium. The bad-url question is now asked at both feature
query doors, so the 13 remaining gaps are a keyframe parser, an EOF recovery
and a substitution scanner, not a fifth reader of the value.
