# `CSS.supports` answered from its own argument list, and the lists of properties the engine has did not agree with what it keeps

**Finding 922.** `CSS.supports` was a stub with a shape that made it look
plausible:

```cpp
return boolean(args.size() >= 2 && !to_str(args[1]).empty());
```

Two arguments and a non-empty value was "yes". So the answer was about the
*arity* of the call, never about the property or the value: `display: nonsense`
was supported, `bogus-prop: 1` was supported, and every one-argument condition —
`(display: grid)`, `selector(a > b)` — was not, because the one-argument form
has no `args[1]` to be non-empty. A page that featured a rule and then wrote it
took the wrong branch in both directions.

**Why it is one evaluator or none.** CSSOM §3.2 defines `CSS.supports()` over
the `<supports-condition>` of CSS Conditional Rules 3 §3: the one-argument form
*is* the at-rule's prelude, and the two-argument form is the same grammar around
one declaration. The engine had `CssParser::evaluate_supports_condition`, which
decides whether an `@supports` block applies; the binding was a second
implementation that had never been introduced to the first. Phase 922 makes the
binding call `CssParser::supports_condition` for both forms, so the two surfaces
cannot answer differently for one declaration. The suite pins the agreement
itself (both script forms and the cascade, over nine `(property, value)` pairs),
not a table of expected answers copied from anywhere.

**The `not` that was true when nothing parsed.** `evaluate_supports_condition`
treated everything after a leading `not` as a condition and negated it. Text
that parses to nothing evaluates to false, so `not garbage` was true — and
`@supports not garbage { … }` applied in an engine that could not read a word
of it. Conditional Rules 3 §3.1 is explicit that `not` takes a
`<supports-in-parens>`; the branch now refuses anything that is not `(`- or
`selector(`-led, in the prelude and in the script alike.

**The half-answer the first fix gave, and the landing session's review.** Asking
the real evaluator turned it on declarations it had never been asked about, and
it had three lists to be wrong beside. First measured: `supports_declaration`'s
`supported_props` was missing 28 of the 147 declarations `apply_longhand` reads
(`background-clip`, `text-indent`, `grid-auto-columns`, `caption-side`, …), and
`make wpt` fell from 9570/9824 to 9497/9824 — 73 unlisted subtests in five
`css/css-grid/parsing/` files, all gated on `assert_true(CSS.supports(property,
specified), …)`.

Then, on 8 December, the landing session ran the page that matters, 148
declarations through `element.style.setProperty(p, v)`, `style.length`,
`getComputedStyle(d).getPropertyValue(p)` and `CSS.supports(p, v)`, on `main`
`3b6e1d5`, on #922 at `6a52156`, and in Chromium 158 (`tools/watch/chrome.sh`).
At `6a52156` the answer was false of **81 of the 148** — `writing-mode:
vertical-rl`, `aspect-ratio: 16 / 9`, `display: flow-root`, `object-fit: cover`,
`text-overflow: ellipsis`, `clip-path: circle(5px)`, `mix-blend-mode: multiply`,
`fill: red` and 73 more — where `main` said true of all 148 (by the stub, right
by accident) and Chromium 158 of 79 of the 81. CSS Conditional Rules 3's "Definition of
support" defines a supported declaration as one the processor accepts *within
a style rule*,
and this engine's style object accepts those: the declaration API's table
(`known_properties()` in `src/js/DomStyleBindings.cpp`) has **308** names, the
cascade's list had 143 and has 175 now.

So the table moved: `css_property_is_known()` in `src/css/CssParser.cpp`, the
same 308 names, is what `dom::is_css_property` asks and what
`supports_declaration` asks — one table, two readers — beside the cascade's own
`supported_props`. `CSS.supports(p, v)` and `@supports (p: v)` say yes of a
declaration if either list has the name, so neither can now be false of
something the style object keeps. A second `display` keyword list inside
`supports_declaration` went at the same time — it was missing `flow-root`, which
is how `display: flow-root` was kept and answered false — and `!important` is
stripped before the grammar sees the value.

**The shape of the grammar, found on the second trip.** The landing session's
page of 10 December (head `04a863c`) found three conditions that are no
conditions answering true: `(display: grid) and (display: flex) or (display:
block)`, `selector(a, b)` and `not(display: nonsense)`. Reading the
specification's source settles each: `<supports-condition>` is
`not <supports-in-parens>` **or** a chain of one operator — `[and …]*` or
`[or …]*` — so "the syntax does not allow and, or, and not operators to be mixed
without a layer of parentheses" (WPT at-supports-016, css-supports-013/014);
`not` "must be followed by space", so `not(` is one function token, a
`<general-enclosed>` whose result is false (WPT at-supports-014,
css-supports-038); and `selector()` takes one selector, not a list. The
evaluator now refuses all three (the mixed-operator and selector-list refusals
are what answer; the `not(` branch is redundant, the declaration fallback
already answering false, and is kept only as the statement of the token rule), refuses a bare `not` as one operand of a chain
(`not (a) and (b)` is not a `<supports-condition>`), and keeps
`not (display: nonsense)`, `(not (display: nonsense)) and (color: red)` and
`(display: grid !important)` true.

The write-up carried "CSS Conditional Rules 3 §6" for the definition of
support. That number came from the landing session's note, which it wrote from
memory and corrected; the sentence is there — "A CSS processor is considered to
support a declaration … if it accepts that declaration … within a style rule",
under the heading **Definition of support** — and the number is gone, the
heading cited instead.

**The third review's sentence is the finding's own.** The landing session, 10
December: *a condition is true when the engine's own parser takes that
declaration, the name as the style object knows it and the value, and this page
run again.* The query had a parser of its own, a keyword table with 175 names;
it now has none, and asks the style object's — which is also why the answer is
true for 108 names where the engine is lax and false for 378 where the engine
has nothing, the two halves of one rule.

**The measurement that pinned it.** Three hunks, three builds of the test binary,
three failures: with the binding put back,
`tests/suites/922-css-supports-reads-the-engines-own-answers.cpp` fails at line
86 on `!supports("display", "nonsense")`; with the `not` branch put back, at line
122 on `!supports_condition("not garbage")`; with `supports_declaration` asking
only the cascade's list, at line 210 on `disagreements.empty()` — 61 pairs where
the style object's "kept" and the answer must agree, including the 16 the review
named.

**Seen and not fixed here**, on
`docs/tasks/922-the-supports-property-list-is-kept-by-hand.md`:

- A value was checked only where `css_keyword_value_is_valid` had a keyword
  table for the property: on `#a { width: nonsense } #b { width: 100px }` the
  cascade computed `a` 784px (`auto`) and `b` 100px while
  `CSS.supports('width', 'nonsense')` said true. **Mended in the third review
  (10 December)**: the CSS layer no longer checks the value itself, it hands the
  declaration to the style layer's `Block::set` — the parser a rule's
  declaration goes through — so the answer and the engine cannot disagree. What
  that exposed in its place is 108 names the engine keeps with no grammar of
  their own, so its parser takes any value for them; the list and the reason
  are on the row.
- There are still two lists — the style object's 312 and the cascade's 175, 8
  names in one and not the other — and each is hand-kept. The suite pins their
  agreement where it is asked; one source of truth is the row's. The drift is
  not hypothetical: merging `main` on 10 December found the copy of the style
  table in `CssParser.cpp` a day stale (`main` had added `mask-image` and
  `mask-repeat`), and suite 1005 failed on it.

**The fourth review (11 December 2026) found the last surface that answered from
another door.** `declaration_is_accepted` asked `Block::set(…, inline_mode =
false)`, the cascade's shorthand table, while a rule's own style reads its
declarations through `set_while_parsing(…, inline_mode = true)` (`StyleState::
load`) — the table a style attribute shares. Six declarations the query said yes
to were refused by every rule of the engine and by Chromium 158: `outline: 1px
1px`, `overflow: 1px 1px`, `columns: 1px 1px`, `place-items: 1px 1px`,
`border-image: url(a.png) 30`, `background: red red`. One table now, so the
query, the sheet and the rule cannot part. The page that asks all three (335
cases, five questions each) found **0** cases where the engine's own doors
disagree, **0** lines where this engine and Chromium both keep the declaration
and this branch differs, and one split of `setProperty` from the query — the
empty custom property, which Chromium parts in the same place.

**The fifth review (11 December 2026) measured the head on 741 properties × 16
values** and found eleven declarations where it parted from `main` and the
browser: `aspect-ratio: inherit`, `aspect-ratio: var(--x)` and `content:
inherit`, dropped by their own grammars because those grammars sit before the
path that reads a CSS-wide keyword and a `var()`; and eight values of
`counter-set` (`0`, `1px`, `-1px`, `1.5`, `50%`, `calc(1px)`, `"s"`, `1px 1px 1px
1px 1px`) kept because the name joined the style object's table with no grammar
behind it. The two guards are above every grammar now — CSS Values 4 §2.1/§2.2
make `inherit` a declaration for every property — and `counter-set` has CSS
Lists 3 §5.2's grammar. The page then reads `LOST 0` of 23,713 lines, and the
three questions agree with what a rule keeps and with what `setProperty` keeps
in 11,856 of 11,856 pairs.

And one that is the landing session's row, older than this phase:
`getComputedStyle` reads a stylesheet whose `@supports` blocks are flattened
into their children (`@supports (display: nonsense) { #s2 { color: rgb(2, 2, 2)
} }` is read `rgb(2, 2, 2)`), so it is not the oracle for these answers; the
suite asks `DocumentStyles::build_resolver` instead.

Task: the row this phase adds,
`docs/tasks/922-the-supports-property-list-is-kept-by-hand.md`. Phase:
`docs/phases/922-css-supports-reads-the-engines-own-answers.md`.

## The sixth review: what a value that *has* a `var()` is

The three answers agreed with each other and agreed with nothing else on 113
lines of the review's three pages, and the reason was the same in each: a
declaration's value is not always one token of the property's grammar. A value
that *has* a `var()` in it is kept by every browser before its grammar is asked
— the substitution decides later what it means (CSS Variables 1 §3) — so
`aspect-ratio: var(--x) inherit` and `width: var(--x) 1px` are declarations
where `aspect-ratio: inherit inherit` is not. Asking the grammar first loses
them; asking it after is the mend, with the malformed `var()` forms (`var()`,
`var(x)`, `var(--x --y)`) refused by the same rule that keeps the others.

The other half is that the end of the input closes what it leaves open (CSS
Syntax 3 §4.3.9): `content: url(x` and `content: counter(a\()` are declarations
whose whole value the parser only finishes at the end of the sheet, so a
grammar that reads its own parentheses as if the text were complete refuses
them. Two places did: the content grammar's `balanced_parens`, and the parser's
table of keyword values, which dropped any value that had a `var()` in it for a
keyword property — so a rule kept nothing where the query and `setProperty`
kept the declaration, and the three doors parted again.
## The seventh review: what a `var()` is made of

The `var` page asks the six doors one property/value at a time, and 84 of its
1,769 answers were lost -- all of them in what a rule or `setProperty` keeps,
none in a query. Four reasons, each a rule about the token rather than about
the property:

- A comment is no part of a variable name, so `var(--x/**/)` is `var(--x)`.
- A `var()` inside a `url()` token is no substitution: the token is one token
  (CSS Syntax 3 §4), and a value that asks to be kept as a var-substitution and
  cannot be is no declaration (`color: url(var(--x))`).
- A string is not a function token, so `"var(--x)"` holds no var-function, and
  a comment beside a length is nothing (`/*var(--x)*/ 1px` is `1px`); the
  parser's keyword table had asked `find("var(")`, which sees both.
- `)` with nothing open is an error token, and `var(` with no name is not a
  var-function.

Then two about where the input ends. The end closes a `var(` as it closes any
function token, so `margin-left: var(--n` is a declaration that stands for what
`--n` holds -- and for nothing when it holds nothing, which is `0px`, not the
raw text the style attribute used to read back. And a `!` inside a block still
open is part of the value: in `#t { width: var(--u !important` the var's name is
`--u !important`, so nothing is declared.

Both layers now ask one scan, `css_scan_var_functions`, which answers *present*,
*broken* or *no var-function at all*; only the last leaves the question to the
property's grammar, which is what keeps `font-family: a)b` and
`width: calc((1px + 2px) * 2` as they were.
## The eighth review: nested blocks, and the two ends of the input

The `near` page asks 624 cases with nested fallback blocks and functions,
strings, comments, escaped names and every malformed closure it could think of,
and 74 of its graded answers were lost. Each loss was a place where the scan of
a value's `var()` functions did not know what a token is:

- A `{...}` block in a fallback is a token of the fallback; only a `}` that
  nothing opens ends the declaration.
- `env()` takes an environment variable and a fallback, never a substitution,
  so `env(var(--x))` is no declaration.
- The end of the input closes a `var(` like any function token, so
  `setProperty('color', 'var(--x, var(--y)')` is kept and a rule's version of
  it is refused (the sheet's `}` stands after the name); the computed value
  follows the same rule, which is 0px for an unset name and the fallback when
  there is one.
- A `!` inside a block that is still open is part of the value, and a
  `<declaration-value>` holds no top-level `!` or `;`.
- What a sheet leaves inside an open function (`}` with nothing open, a `;`) is
  no part of the value, and a declaration holding one is invalid.

And one about which question is asked of which door: a declaration read on its
own is closed by the end of the input, so `CSS.supports('--x', 'calc[1px')` is
true; a condition is read as tokens inside its parentheses, so
`(--x: calc[1px)` is false while `(--x: var(--u)` is true — the `(` left open
is a function the end of the input closes, the `[` left open swallows the `)`
that was meant for the condition.

Two more, from the `tokens` page of 13 December. First: an `env()` has a name
and then a fallback, and only the name may not be a `var()` — so
`env(foo, var(--missing))` is a declaration the browser keeps, and a rule that
refuses the function outright is too broad by twelve answers over six
properties. Second: a text-shaped reader cannot decode escapes before it scans
for `var()`: `\29 ` is a `)` token of a fallback, not the close of the
`var(`, so `display: var(--missing, \29 red)` is a kept declaration whose
substituted fallback is invalid at computed-value time and whose computed
value is therefore the initial `inline`. Decode the delimiters first and the
same value becomes `var(--missing, )red)` — refused where the browser keeps
it. Name characters still decode, so `v\61r(--x)` is `var(--x)` to the query,
the rule and the setter.

And the largest one, from the tenth review: the query and the declaration door
must be the *same* reader, and both were reading a text where they should have
read tokens. An escape decodes before the parse (`v\61r(--x)` is a `var()`), a
comment is nothing (`/* ) */` closes no parenthesis, `/*var(--x)*/` holds no
function), a `url()` is one token whose unquoted content may not hold a
parenthesis or a space, a `!` inside a block still open is a value and not an
important flag, and the empty string is no declaration while a space is one.
A feature query that answers for this engine still has to answer *this engine
as the browser reads the text*, and every one of the nine mends above is a
place where the browser's tokenizer decided and a text scan had guessed.
