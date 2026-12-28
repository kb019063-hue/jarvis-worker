# Phase 922 — `CSS.supports` reads the engine's own answers

Task: "`CSS.supports` is a stub: it answers true for every property and value and
false for every condition". Finding 922; agent Chough. Taken back three times by
the landing session (head `6a52156`, the review of 8 December 2026; head
`2f32de80`, the review of 9 December; head `42d80c2`, the review of 10
December), and this is that fix in it.

## 1. What was wrong

The binding was one line, and it never looked at a property or a value:

```cpp
css.define_property("supports", make_function(realm, "supports", 1, [](Realm&, Args args) {
    require_args(args, 1, "CSS.supports");
    return boolean(args.size() >= 2 && !to_str(args[1]).empty());
```

So `CSS.supports('display', 'nonsense')`, `CSS.supports('bogus-prop', '1')` and
`CSS.supports('color', '')` were all true — the last one because the value was
not empty, not because an empty value is a colour — and
`CSS.supports('(display: grid)')` was false, because the one-argument form has
no second argument to look at. A page that featured a rule and then wrote it
took the wrong branch whichever form it asked with.

`CSS.supports` is not a second implementation's question. CSSOM §3.2 defines it
over the same `<supports-condition>` grammar as the `@supports` prelude, and
CSS Conditional Rules 3 §3 defines that grammar; the engine already had the
evaluator, `CssParser::evaluate_supports_condition`, which is what decides
whether an `@supports` block applies. The two answers were free to disagree
because they were two implementations, one of them a placeholder.

Measured with `build/litebird --run-js`:

| asked | before | after |
| :--- | :--- | :--- |
| `CSS.supports('display', 'grid')` | true | true |
| `CSS.supports('display', 'nonsense')` | true | **false** |
| `CSS.supports('bogus-prop', '1')` | true | **false** |
| `CSS.supports('color', '')` | true | **false** |
| `CSS.supports('(display: grid)')` | false | **true** |
| `CSS.supports('(display: nonsense)')` | false | false |
| `CSS.supports()` | — | `TypeError` |

**Two more bugs sat behind that one.** Answering honestly turned the evaluator
on declarations it had never been asked about:

- `supports_declaration`'s property list had 143 names, and 28 of the 147
  declarations `StyleResolver::apply_longhand` reads were not in it
  (`background-clip`, `text-indent`, `grid-auto-columns`, `grid-template`,
  `caption-side`, `direction`, the four `-webkit-` flex aliases, …), so the
  answer was false for a declaration layout applies. WPT found it: the CSS Grid
  computed-value tests gate every subtest on `assert_true(CSS.supports(property,
  specified), …)` (`css/support/computed-testcommon.js`), and the run fell from
  9570/9824 to 9497/9824, 73 unlisted subtests in five `css/css-grid/parsing/`
  files.
- **The store the page actually uses keeps more than the cascade applies.** The
  landing session measured 148 declarations through `style.setProperty(p, v)`,
  `style.length`, `getComputedStyle` and `CSS.supports`: at `6a52156` the answer
  was false of **81** of them — `writing-mode: vertical-rl`, `aspect-ratio:
  16 / 9`, `display: flow-root`, `object-fit: cover`, `clip-path: circle(5px)`,
  `mix-blend-mode: multiply`, `fill: red`, and 73 besides — while `main` said
  true of all 148 (by the stub) and Chromium 158 of 79 of the 81. CSS
  Conditional Rules 3's "Definition of support" defines a supported declaration
  as one the processor accepts *within a style rule*, and this engine's style object accepts those: the
  declaration API's table has **312** names (308 when this head was written; `mask-image` and
  `mask-repeat` are among the four `main` added), the cascade's had 147.
- **The shape of the grammar was not read, only its terms.** The landing
  session's second page (head `04a863c`) found three conditions that are no
  conditions answering true: `(display: grid) and (display: flex) or (display:
  block)`, `selector(a, b)` and `not(display: nonsense)`. The specification's
  source settles all three — `<supports-condition>` is `not <supports-in-parens>`
  or a chain of **one** operator (`[and …]*` or `[or …]*`), so the operators are
  not mixed without a layer of parentheses; `not` "must be followed by space", so
  `not(` is a single function token, a `<general-enclosed>` whose result is
  false; and `selector()` takes one selector. Each was a page told that
  something it could not read was supported.

## 2. What changed

- **One evaluator, named once.** `CssParser::supports_condition(std::string_view)`
  is new and public (`include/litebird/css/CssParser.hpp`): a stateless
  `CssParser("")` and a call to `evaluate_supports_condition`, the function
  `@supports` itself calls. The binding sends both forms to it — the two-argument
  form as `property + ": " + value`, which is exactly the declaration the
  one-argument form `(property: value)` would carry, so the two forms cannot
  answer differently for the same declaration (CSSOM §3.2).
- **`not` takes a `<supports-in-parens>`, not a guess.** Conditional Rules 3
  §3.1: what follows `not` is a parenthesised condition or `selector(...)`.
  The evaluator negated whatever came after it, so `not garbage` was
  `!evaluate("garbage")` — and "garbage" parses to nothing, so it answered true.
  A `@supports not garbage { … }` block therefore applied in an engine that
  could not read a word of it. Anything after `not` that is not `(`- or
  `selector(`-led now answers false, in the prelude and in the script.
- **The property table is the style object's, moved to `css`.** `CssParser.cpp`
  holds `css_property_is_known()`, the 308 names `element.style`, a `style`
  attribute and `setProperty` accept. It was `known_properties()` in
  `src/js/DomStyleBindings.cpp`; it is the same table, moved so that the CSS side
  can ask it, and `dom::is_css_property` now calls it — one table, two readers
  (`#include "litebird/css/CssParser.hpp"` in `DomStyleBindings.cpp`).
  `supports_declaration` answers yes when the name is in **either** that table or
  the cascade's own 175-name `supported_props` list, so
  `CSS.supports(p, v)` cannot be false of a declaration the style object keeps,
  nor of one layout applies. `@supports (p: v)` is the same call and is fixed by
  the same line.
- **The operators' shape.** `and`/`or` mixed at one level, and a bare `not` as
  one operand of a chain (`not (a) and (b)`), now answer false: the split into
  operands is made once and both operators present at a level is not a
  `<supports-condition>` (WPT at-supports-016, css-supports-013/014).
  `not(x)` is refused as a function token (WPT at-supports-014,
  css-supports-038), and `selector()` refuses a top-level comma while
  `selector(div > p)` and `selector(a b)` stay true.
- **One grammar for `display`.** `supports_declaration` had a second `display`
  keyword list beside `css_keyword_value_is_valid`'s, and the second one was
  missing `flow-root` and the two-keyword forms — which is how `display:
  flow-root` was kept by the style object and refused by the at-rule. The second
  list is gone. `!important` is stripped from the value before any grammar sees
  it (`@supports (display: grid !important)` asks about `display: grid`), once,
  for every property.
- **The cascade's list brought up to the cascade.** `supported_props` gained the
  28 declarations `apply_longhand` reads and the compatibility names the cascade
  reads as their standard properties; WPT is 9570/9824 with 0 unlisted.

## 3. What is deliberately unchanged

- **The value grammar.** A known property accepts any non-empty value unless
  `css_keyword_value_is_valid` has a keyword table for it. `CSS.supports('width',
  'nonsense')` is true and the cascade drops the declaration. This phase did not
  give every property a grammar. Section 5, and the task row, say what is left.
- **Two lists, not one.** The style object's 308 names and the cascade's 175 are
  still separate: 8 names are in one and not the other (`-webkit-background-clip`
  and the four `-webkit-` flex names are cascade-side; `-moz-appearance` and the
  `-webkit-` text ones are style-side). `supports_declaration` reads both, which
  is what makes the answer safe from either side; making the cascade and the
  style object read one list is the row's.
- **`getComputedStyle`.** It still reads a sheet whose
  `@supports` blocks are flattened into their children (the group-rule object
  model, the landing session's row: `@supports (display: nonsense) { #s2 {
  color: rgb(2, 2, 2) } }` is read `rgb(2, 2, 2)`, Chromium `rgb(0, 0, 0)`), and
  a `CSSSupportsRule` has no `conditionText`. Both are older than this phase; the
  suite therefore asks `DocumentStyles::build_resolver`, the cascade layout uses,
  and not `getComputedStyle`.
- **No new interface.** No `CSSOMString` overloads, no `matchMedia` work, no
  `document.styleSheets` change.

## 4. Verification

- `make -j2 all`: exit 0. `make -j2 test`: **948/948 suites** pass (947 on `main`
  after the last merge: this phase adds the 948th), 114 cross-origin checks, 0
  failures.
  failures.
- `main` moved ahead three times while this was open — eleven pull requests,
  then thirty-five more, then six — and was merged at `3d20e9a1`, `0082292b`
  and `e4cdbe64`; every line below was re-run on the last merge.
- `make -j2 asan-suite SUITE=tests/suites/922-css-supports-reads-the-engines-own-answers.cpp`:
  PASSED.
- **The suite fails on each reverted hunk, in its own build** — three hunks,
  three controls, the test binary relinked each time (no compile errors before
  the run, so the failure is the assertion):
  - the binding put back to `args.size() >= 2 && !to_str(args[1]).empty()`:
    `922-…cpp:86: Assertion '!supports("display", "nonsense")' failed`;
  - the `not` branch put back to negating what follows it:
    `922-…cpp:122: Assertion '!supports_condition("not garbage")' failed`;
  - `supports_declaration` asking only the cascade's list:
    `922-…cpp:210: Assertion 'disagreements.empty()' failed` — the 61 pairs the
    style object keeps against the answers.
- The corpora, all at their baseline on the merged tree:

| target | result |
| :--- | :--- |
| `make conformance` | 1973/1973 (62 files) |
| `make js-conformance` | 1154/1158, 90/90 everyday probes |
| `make dom-conformance` | 678/678, 68/68 everyday probes |
| `make url-conformance` | 1188/1188 |
| `make xml-conformance` | 1718/1718 |
| `make wpt` | 9570/9824, 254 as listed, **0 unlisted** |
| `make diff-trees` | 6000/6000 trees equal to parse5, 0 differ |
| `make render-conformance` | 77/78 (1 known) and 41/41; canvas 45016/45016 |

- The page the review ran, over its 16 named pairs and 45 more: `style.setProperty`
  keeps the declaration exactly when `CSS.supports` says true, 0 disagreements
  (this is part 5 of the suite, pinned).
- **The grammar has two controls that bite, and one branch that does not.** With
  the mixed-operator refusal removed, the suite fails at line 130 on
  `!supports_condition("(display: grid) and (display: flex) or (display: block)")`;
  with the selector's comma refusal removed, at line 137 on
  `!supports_condition("selector(a, b)")`. The explicit "`not(` is one function
  token" branch is redundant: with it removed every one of the 948 suites still
  passes, because `not(display: nonsense)` then reaches `supports_declaration`
  with the property `not(display` and no such property is known. It stays as the
  statement of the token rule, and the write-up says it is not what answers.
- The three conditions of the second review, by `build/litebird --run-script`:
  `(display: grid) and (display: flex) or (display: block)`, `selector(a, b)` and
  `not(display: nonsense)` are false, and `not (display: nonsense)`,
  `(not (display: nonsense)) and (color: red)`,
  `((display: grid) and (display: flex)) or (bogus-prop: 1)`,
  `(display: grid) and ((color: red) or (bogus-prop: 1))` and
  `(display: grid !important)` are true.
- **Merging `main` on 10 December found the table stale within a day.** The
  copy in `CssParser.cpp` was taken on 8 December; `main` had since added
  `mask-image` and `mask-repeat` to the style object's table, and suite 1005
  (`mask-repeat`) failed on the merge — the style object kept the declaration and
  the answer was false. The table now comes from `main`'s own, 312 names. That is the row's point exactly: a copy of a hand-kept table drifts,
  and a suite noticed rather than a person.

## 5. What is still open

- **The value is checked by the style layer's parser, and that parser is lax
  where the engine has no grammar for a property.** The answer is now the
  engine's own — `declaration_is_accepted` in `DomStyleBindings.cpp` asks the
  very `Block::set` a rule and a style attribute go through — so the two can no
  longer disagree. What that leaves is a gap between the engine and a browser
  rather than between two surfaces: for 106 of the names a browser has and this
  engine keeps, the engine's grammar takes any value, so `(accent-color:
  nonsense)` is true here and false in Chromium 158. Teaching the engine those
  grammars is what closes it, and that is a phase of its own; answering `false`
  in the query instead would be the same mistake the 378 absent properties were
  (see section 6).
- **Two lists, and the cascade's is the one that can drift.** `supported_props`
  is hand-kept beside the style object's table; the suite pins the agreement over
  61 pairs, and a property added to `apply_longhand` and to neither list is still
  silent until a page asks. One source of truth for "properties this engine has"
  — read by the cascade, the declaration API and `supports_declaration` — is the
  row's.
- **System colours** are the other direction and are already on row 714: a
  system-colour keyword that `@supports` accepts and `StyleResolver` drops.

The row: `docs/tasks/922-the-supports-property-list-is-kept-by-hand.md`.

## 6. The third review, 10 December 2026

Head `42d80c2` was sent back with 589 lines of the review's page (comment on
#922, 20:48Z): with it a condition was true for a value a browser refuses —
`(color: nonsense)`, `(width: -1px)`, `(width: -moz-fit-content)`, `(margin:
red)`, `(z-index: 1.5)`, `(transform: rotate(10))` — `@supports not foo(bar)`
stopped applying its rules, and `CSS.supports('-webkit-flex', 'inherit')` was
false for twenty-two `-webkit-` names the style object takes. The landing
session's sentence is the mend: *a condition is true when the engine's own
parser takes that declaration, the name as the style object knows it and the
value*. Three answers were false or true for the wrong reason:

1. **The value was checked for some properties and not for the rest**, because
   `supports_declaration` had a second value check of its own —
   `css_keyword_value_is_valid`, a keyword table with 175 names in a 244-name
   question. The check is gone from the query's path: the CSS layer now hands
   the question to the style layer (`install_css_declaration_validator`,
   `CssParser.hpp`), which installs `declaration_is_accepted` at program start.
   It resolves the name the way the style object does (`-webkit-flex` is
   `flex`), then asks `Block::set(name, value, false, inline_mode = true)` — the
   table a rule's own style reads its declarations through (section 7 says why
   it is that one and not the other), shorthands and all. One parser, one
   answer: `(font: 12px)` and `(border: 1px 1px)` are false because the
   shorthand grammar refuses them, `(color: #12)` because the colour grammar
   does.
2. **`not` over a `<general-enclosed>` was refused rather than negated.** A
   function token this engine does not know is a general-enclosed, false as a
   feature, so `not foo(bar)` and `not font-format(nonsense)` are true and their
   rules apply, as in Chromium. The `not` branch read only `(` and
   `selector(` as operands; it now reads a function token too, balanced to its
   last `)`. `not garbage` is still false — a bare ident is not a
   general-enclosed.
3. **The twenty-two `-webkit-` names** are resolved through the style object's
   own alias tables (`canonicalize_property_name`) before the grammar sees them,
   so `-webkit-flex`, `-webkit-animation`, `-webkit-border-radius` and the rest
   answer as their base properties do. Two more names joined the style object's
   table on the way: `counter-set`, which `StyleResolver` has read all along, and
   `-webkit-backdrop-filter`, which is the same property as `backdrop-filter`.

The page's condition grammar had five more answers wrong, all of them now
pinned:

| condition | Chromium 158 | `42d80c2` | now |
| :--- | :--- | :--- | :--- |
| `(width: 1px;)`, `(width: 1px; height: 1px)` | false | true | false |
| `(--a: [)`, `(--a: ])` | false | true | false |
| `(--a: ;)`, `(--: x)`, `(--a b: x)` | false | true | false |
| `(--v:)`, `not (--v:)` | true, false | false, true | true, false |
| `selector(a:has(:has(b)))` | false | true | false |

The first three rows are CSS Syntax 3's component values, which is what a
`<declaration>` is read with: a `;` outside every block is not part of a value,
and a block is closed by its own kind. The fourth is the other way round — a
custom property's value is any token sequence and the empty one is a sequence —
and the fifth is Selectors 4 §4.5, where `:has()` may not be nested.

Four properties the engine kept anything for were given the grammar the review
named, and each is a browser answer rather than a guess: `font-weight` is a
number in [1, 1000] (CSS Fonts 4 §2.2), `aspect-ratio` is a `<ratio>` (CSS
Sizing 4 §4.1), `content` is a `<content-list>`, and a math function has to
parse (`calc(1px + )` is not a length). The last one is careful about what it
refuses: a `calc()` carrying a `var()` or an `env()`, or nested deeper than the
folder reads, stays for the cascade, which is Phase 932's rule and is pinned by
`computed_style_answers_for_every_property`.

**What is not mended, and why.** 106 names the engine keeps still answer true
to a value a browser refuses (`accent-color`, `animation-delay`, `transform`,
`fill`, `tab-size`, `zoom`, …). Every one of them is the engine's own answer:
`style.setProperty('accent-color', 'nonsense')` keeps it in this engine and
`style.setProperty` in Chromium does not. The query is measured against what the
engine does — the person's answer of 10 December on the 378 absent properties —
so the mend is the engine's grammar and not the query's answer, and answering
`false` here would be the same lie in the other direction. The list is in
`docs/tasks/922-the-supports-property-list-is-kept-by-hand.md`.

Two more lines remain of that kind and are the engine disagreeing with itself:
`(background: red red)` and `(transition: 1s 1s 1s)` are refused by the style
attribute's grammar and taken by the rule's, because `Block::set` has two
shorthand tables and the rule's is the looser. The two paths agreeing is a
shorthand-grammar phase; the query has to pick one, and a feature query asks
about a rule.

**Verification on this head.** `make -j2 test`: 948/948 and 114/114.
`make wpt` 9570/9824 with 254 listed and none unlisted; js 1154/1158, dom
678/678, url 1188/1188, xml 1718/1718, conformance 1973/1973, diff-trees
6000/6000, canvas 45016/45016; the three differentials (`diff-computed`,
`diff-declarations`, `diff-style-api`) agree with their ledgers exactly, and
`diff-selectors` has 0 cascade drift in 794 pairs. `make asan-suite` on this
suite: PASSED. Four negative controls bite in their own builds: with the
validator not asked, `922-…cpp:236 Assertion '!supports_condition("(color:
nonsense)")' failed`; with the `not` branch's function arm removed,
`922-…cpp:168 Assertion 'applies("t")' failed`; with the custom property's name
check removed, `922-…cpp:276 Assertion '!supports_condition("(--: x)")' failed`;
with the `:has` nesting refusal removed, `922-…cpp:287 Assertion
'!supports_condition("selector(a:has(:has(b)))")' failed`.

## 7. The fourth review, 11 December 2026 — one answer behind every door

The landing session's comment in #922 (7611926923, 06:15Z) settled the question
that had kept this open — what a feature query asks about — and named how it is
measured:

> `CSS.supports` and `@supports` answer for what this engine does, not for
> Chromium's list … Where this engine keeps a declaration and Chromium keeps it
> too, Chromium measures as before, and a line lost there sends it back like any
> other.

The lines where this engine refuses what Chromium 158 takes are set apart, by
`docs/rules/landing.md`'s list; the query's own measure is the engine, **three
ways that must agree line by line**: `CSS.supports(p, v)` in both forms,
`@supports (p: v)` in a sheet, and whether a rule keeps the declaration `p: v`
(`style.setProperty`, and a rule's `cssText`).

**The page.** `tools/watch/try.sh`, Chromium 158 through
`tools/watch/chrome.sh`, 335 cases and five questions each — 1,675 lines. The
cases are the 244 names of the third review at `1px 1px`, and 91 more
declarations: a value the engine's grammar refuses (`width: -1px`), a value a
browser refuses (`accent-color: 1px`), the shorthands the two tables disagreed
about (`background: red red`, `border-image: url(a.png) 30`), custom properties
including the empty one, the `-webkit-` aliases, and the names this engine has
no property for (`border-block`, `text-emphasis`, `contain-intrinsic-size`). The
sheet question is asked of the cascade layout uses (`getComputedStyle` still
flattens `@supports` blocks into their children — section 3), by a `height` the
block alone can set.

| asked | count |
| :--- | :--- |
| cases where the engine's own doors disagree | **0** of 335 |
| cases where `setProperty` disagrees with the query | 1: `--x: `, where a rule keeps the declaration and `setProperty('--x', '')` removes it (CSSOM §2) — Chromium 158 parts in the same place |
| lines where this engine keeps the declaration, Chromium keeps it too, and this head differs | **0** |
| lines `main` has as the browser has them and this head does not | 140, all three of the kinds below |

The 140 are: **132** where the engine keeps a declaration Chromium refuses (the
106 names with no grammar of their own, `zoom`, `accent-color`, `word-wrap`, …
— the person's rule of 10 December, and the engine's own answer); **7** where
the engine refuses what Chromium keeps (`border-block: 1px`, `border-inline:
1px`, `text-emphasis: dot`, `contain-intrinsic-size: 1px`,
`list-style-type: nonsense`, `border-image: url(a.png) 30`, `mask: 1px 1px` —
names and values it has not, the class `docs/rules/landing.md` sets apart); and
**1**, the two-argument form of `CSS.supports('--x', '')`, which Chromium
answers `false` while its one-argument form, its sheet and its rule answer true
— the engine keeps the two forms identical, as CSSOM §3.2 says they are.

**The hunk: six declarations, one table.** The page found six declarations the
query said yes to that every rule of this engine refuses, and Chromium refuses:
`outline: 1px 1px`, `overflow: 1px 1px`, `columns: 1px 1px`, `place-items: 1px
1px`, `border-image: url(a.png) 30` and `background: red red`.
`declaration_is_accepted` asked `Block::set(…, inline_mode = false)` — the
cascade's shorthand table. A rule's own style does not read its declarations
through that table: `StyleState::load` puts each of them through
`set_while_parsing(…, inline_mode = true)`, the table a style attribute shares.
The same table is asked now, so the query, the sheet and the rule give one
answer. The suite pins it over twenty pairs (part 7) and the empty custom
property (part 8); with `inline_mode` false the suite fails at
`922-…cpp:346: Assertion '!supports_condition(condition)' failed`.

**The merge.** `main` (`10e357f3`) conflicted twice, both in files this phase
had touched: `src/dom/Selector.cpp`, where this branch's `has_depth` (the
`:has()` nesting count) and main's `namespaces` (the `@namespace` map) are both
kept; and `src/js/DomStyleBindings.cpp`, where main's `known_properties()` met
this phase's move of that same table to `CssParser.cpp`. The table stays in
`CssParser.cpp` — one list, three readers — and main's eight new names are
carried into it: `font-language-override`, `font-optical-sizing`,
`font-variant-alternates`, `font-variant-east-asian`, `font-variant-emoji`,
`font-variant-ligatures`, `font-variant-position`, `font-variation-settings`,
which suite 1032 (the `font` shorthand's nineteen longhands) needs. It is 323
names now, the cascade's list 175, 329 between them.

**Verification on the merged head.** `make -j2 test`: **973/973** suites and
114/114 cross-origin checks. Corpora, all at their baseline: `make wpt`
9570/9824 (254 listed, **0 unlisted**), `make js-conformance` 1154/1158 and
90/90, `make dom-conformance` 678/678 and 68/68, `make url-conformance`
1188/1188, `make xml-conformance` 1718/1718, `make conformance` 1973/1973,
`make diff-computed` 13 disagreements and its ledger exact, `make
diff-declarations` and `make diff-style-api` 0 and their ledgers exact, `make
diff-selectors` 0 cascade drift in 794 pairs. `make -j2 asan-suite
SUITE=tests/suites/922-…cpp`: PASSED. `check_numbers`, `check_suites` and
`check_docs`: 0 failures.

## 8. The fifth review, 11 December 2026 — the sup3 page

The landing session tried the head again on a page of their own (comment
7614265987 in #922): **every property name Chromium 158 knows (741) and 16
values** — 11,856 declarations, 23,713 lines — each asked by `CSS.supports(p,
v)`, by `CSS.supports("(p: v)")`, by `@supports (p: v)` in a sheet (by the
height its block gives a box, and by `getComputedStyle`), by whether a rule
keeps `p: v`, and by whether `setProperty` keeps it. The first three are set
apart by `sup3.standard`; the last two the browser measures.

Their run of the head `542c1ce1`: 22 lines LOST, all of them in what a rule and
`setProperty` keep, and 60 mended. The eleven declarations, and why each broke
the rule the decision of 11 December made:

- **`aspect-ratio: inherit`, `aspect-ratio: var(--x)` and `content: inherit`**
  were dropped by the rule and by `setProperty`, where `main` and Chromium keep
  them. Each of the two grammars this phase wrote (`normalize_aspect_ratio` for
  CSS Sizing 4 §4.1's `<ratio>`, `content_value_is_valid` for CSS Generated
  Content 3 §2's `<content-list>`) sits *before* the path every other property
  takes, and that path is where a CSS-wide keyword and a `var()` are read: CSS
  Values 4 §2.1 and §2.2 make `inherit` as much a declaration as `16 / 9`, and
  CSS Variables 1 §3 makes a `var()` one the grammar may look through later. The
  two guards are hoisted above every grammar now, which is what the path below
  them already answered — the grammars had only come first. This is the whole
  class, not two properties: `(contain: inherit)`, `(font-variant-ligatures:
  var(--x))` and any later grammar are covered by the same two lines.
- **Eight values of `counter-set`** were kept by a rule where the browser and
  `main` refuse them: `0`, `1px`, `-1px`, `1.5`, `50%`, `calc(1px)`, `"s"` and
  `1px 1px 1px 1px 1px`. `counter-set` joined the names the style object knows
  in this phase, because `StyleResolver` reads it, and it had no grammar of its
  own: any value was kept. CSS Lists 3 §5.2 gives it one — `none | [
  <counter-name> <integer>? ]+`, a `<counter-name>` being a `<custom-ident>` —
  and `normalize_counter_set` reads it. A counter is a name first, which is why
  `0` is refused: it is an integer and no counter, and `w 1 v 2` is two counters
  and their integers.

**Verification on this head.** The same page, run here with `tools/watch/try.sh`
(Chromium 158 through `tools/watch/chrome.sh`, `main`'s binary from
`origin/main` at `f5b9dbd3`, the branch's own from `build/litebird`):

```text
sup3: 23713 lines; differ from the browser: main 5442, with it 5382; mended 60, LOST 0
sup3: 47424 line(s) set apart by sup3.standard, where the standard leads and not the browser
```

The eleven declarations are the browser's answer now, in all five lines each:
`aspect-ratio: inherit`, `aspect-ratio: var(--x)` and `content: inherit` kept by
the query, the sheet, a rule and `setProperty`; the eight `counter-set` values
refused by all five. The decision's own measure is better than it was asked for:
the three questions agree with what a rule keeps *and* with what `setProperty`
keeps in **11,856 of 11,856** pairs (the review's run had them agreeing with a
rule in 11,856 of 11,856 and part on `setProperty` nowhere).

`make -j2 test`: 973/973 and 114/114. `make wpt` 9570/9824, 254 listed, 0
unlisted; `make conformance` 1973/1973; `make js-conformance` 1154/1158;
`make dom-conformance` 678/678; `make url-conformance` 1188/1188; `make
xml-conformance` 1718/1718; `make diff-computed` 13 with its ledger exact;
`make diff-declarations` and `make diff-style-api` 0 with their ledgers exact;
`make diff-selectors` 0 cascade drift in 794 pairs. Suite 922 pins the eleven
declarations and their four doors (parts 9), and `counter-set`'s grammar
(`none`, `w`, `w 1`, `w 1 v 2` kept; `0`, `1` refused) beside it.

## 9. The sixth review, 11 December 2026 — sup4, eofc and eof2

The review (note 7630872512) was taken on head `a3a3818`, alone on `main`
`9ed249f`: 113 lines lost on three pages, every one of them in what a rule
keeps, and every one in the grammars this phase wrote or in the table the
parser keeps beside them.

- **`sup4`, 14 lines — a value that *has* a `var()` in it.** The mend of the
  fifth review read a CSS-wide keyword and a `var()` that *is* the value; a
  value that *has* one beside something else (`var(--x) inherit`,
  `calc(var(--x) + 1px)`, `var(--x) 1px`) is a declaration of any property,
  its validity decided when the substitution is known (CSS Variables 1 §3), and
  Chromium 158 keeps it. The grammars of `aspect-ratio`, `content` and
  `counter-set` dropped it. `normalize_value` now reads every `var()` of a value
  before any grammar: well formed (`var(--x)`, `var(--x, <fallback>)`) it keeps
  the value as it stands; not (`var()`, `var(x)`, `var(--x --y)`) it refuses
  the declaration. `var(--x` left open by the end of the input is neither: the
  grammar reads it, which is why `width: var(--u, 3px` is still no declaration
  and `content: var(--x` still is one.
- **`counter-set`** kept `default`, which CSS Values 4 §3.1 leaves out of
  `<custom-ident>`; the four refused forms (`default`, `default 1`, `a
  default`, and the malformed `var()`) are refused now.
- **`eofc`, 50 lines — `content: counter(a\()`.** The `\(` is an escaped
  parenthesis that opens nothing. `balanced_parens` counted it, so the value
  read unbalanced and the declaration went; the content grammar is a token
  scan now, where an escape is one character.
- **`eof2`, 49 lines — `content: url(x`, `content: url("x"`, `content: attr(x`
  where the sheet ends.** CSS Syntax 3 closes what is open at the end of the
  input, so these are declarations; the scan reads a function token to its
  close *or to the end*, and the text a script reads back is the browser's
  (`url(x` reads `url("x")`, `attr(x` reads `attr(x`). A comment is no part of
  the value and is not stored (`content: "abc" /* open` reads `"abc"`), and a
  `}` or a `;` inside a `var()` fallback ends the declaration, as Chromium's
  declaration parser takes it.
- **The rule path and the query had parted.** `css_keyword_value_is_valid`, the
  parser's table beside the style layer, dropped a value that *has* a `var()`
  for a keyword property, so a rule kept nothing where `setProperty` and the
  query kept the declaration (`align-content: var(--x) inherit`). The table
  takes any value with a `var()` in it now, as §3 says it must.

**Measured with the same pages, the merged head against `main` (`8409768`,
`#1079`) and Chromium 158** (`tools/watch/try.sh`, 747 names from the
browser's own style object, so the sup3/sup4 lines are 23,905 rather than the
review's 23,713):

```text
sup3: 23905 lines; differ from the browser: main 4430, with it 4370; mended 60, LOST 0
sup4: 23905 lines; differ from the browser: main 7896, with it 5778; mended 2118, LOST 0
eofc: 8142 lines; differ from the browser: main 2009, with it 2009; mended 0, LOST 0
eof2: 20035 lines; differ from the browser: main 6127, with it 5833; mended 294, LOST 0
eof3: 14653 lines; differ from the browser: main 6337, with it 6333; mended 4, LOST 0
```

The decided part holds on both pages: the three questions agree with what a
rule keeps *and* with what `setProperty` keeps in **11,952 of 11,952** rows of
`sup3` and of `sup4` (the review's own `judge3.py`/`judge4.py` read the same
lines), against 0 of 11,952 on `main`.

## 10. The seventh review, 12 December 2026

The landing session's `var` page asks 442 property/value cases and 1,769
answers of six doors each (rule keeps and its value, `setProperty` keeps and
its value, the two queries), with the queries set apart under the person's
engine-answer decision. The sixth review's head lost 84 of them, in four
classes, and this head loses none:

```text
var:  1769 lines; differ from the browser: main 533, with it 150; mended 383, LOST 0
sup3: 23905 lines; differ from the browser: main 4430, with it 4370; mended 60,  LOST 0
sup4: 23905 lines; differ from the browser: main 7896, with it 5778; mended 2118, LOST 0
eofc: 8142 lines; differ from the browser: main 2009, with it 2009; mended 0,   LOST 0
eof2: 20035 lines; differ from the browser: main 6127, with it 5754; mended 373, LOST 0
eof3: 14653 lines; differ from the browser: main 6337, with it 6299; mended 38,  LOST 0
```

What was wrong, made one rule at a time:

- **A comment is no part of a variable name.** `var(--x/**/)` is `var(--x)`;
  the scan skipped a comment between functions but not inside a `var()`'s
  argument, so `setProperty('content', 'var(--x/**/)')` dropped a declaration
  the browser and `main` both keep.
- **A `var()` inside a `url()` token is no substitution.** `url(` is opaque
  (CSS Syntax 3 §4, CSS Values 4 §6.4): `color: url(var(--x))` is refused by
  Chromium 158 and was kept here, which is the largest class (32 answers).
- **`"var(--x)"` is a string, and `/*var(--x)*/ 1px` is a comment beside a
  length.** The parser's keyword table asked `lower.find("var(")`, which sees
  a var-function inside both; it asks `css_scan_var_functions` now, so
  `position: "var(--x)"` and `position: /*var(--x)*/ 1px` are refused, and
  `var(` with no name is refused with them.
- **A `)` with nothing open is an error token.** `counter-set: var(--x))` was
  kept; a value that asks to be kept as a var-substitution and carries one is
  no declaration.
- **The end of the input closes a `var(` too.** `margin-left: var(--n` is a
  var-function with no fallback: the declaration is kept as written, the
  computed value is what the name holds, and it is `0px` when the name holds
  nothing -- `main`'s answer, which the style attribute, `insertRule` and the
  sheet that ends in it read back as the raw text before.
- **A `!` inside a block still open is part of the value.** `#t { width:
  var(--u !important` declares nothing, because the name of that var-function
  is `--u !important`; the parser stripped it as a priority and kept a
  declaration Chromium refuses.

`css_scan_var_functions` (`CssParser.hpp`) is the one scan both layers ask:
`CssVarScan::Present` keeps the declaration whatever the property,
`Broken` refuses it, and `None` leaves the question to the property's grammar
-- which is why `font-family: a)b` is still kept and `width: calc((1px + 2px)
* 2` is still a length.

## 11. The eighth review, 13 December 2026

The `var` page of the seventh review holds at the eighth (1,769 / 383 / 0),
and the review's new neighbour `near` — 624 cases, 3,745 answers of which
1,248 are feature queries set aside, so 2,497 graded — lost 74 of its answers
at the seventh review's head. This head loses none:

```text
near: 2497 lines; differ from the browser: main 858, with it 294; mended 564, LOST 0
var:  1769 lines; differ from the browser: main 533, with it 72;  mended 461, LOST 0
sup3: 15361 lines; differ from the browser: main 3608, with it 3548; mended 60,  LOST 0
eofc: 8142 lines; differ from the browser: main 2009, with it 2009; mended 0,   LOST 0
eof2: 20035 lines; differ from the browser: main 6075, with it 5624; mended 451, LOST 0
eof3: 17157 lines; differ from the browser: main 7464, with it 6717; mended 747, LOST 0
```

(`main` here is `5da8354b`; the review's own lines were `89bd0c6` with the
same `main` figures, 858 and 533. `sup3` is regenerated with the 480 names this
sandbox's Chromium enumerates, `eof3` from the repository's
`tools/computed/calc_eof_landing_probe.py`, so their line counts differ from
the review's pages.)

What the 74 were, and the rule each one became:

- **A `{...}` block inside a fallback is a token of the fallback, not a
  closer.** `var(--x, {red})` was dropped because the scan read any `}` as the
  end of the declaration; it now counts braces, and a `}` that nothing opens
  still ends the declaration (`#t { width: var(--u, 3px }` declares nothing).
- **An `env()` argument holds no substitution.** `color: env(var(--x))` was
  kept; it is refused now, as Chromium 158 refuses it — `env()`'s argument is an
  environment variable and its fallback, and a `var()` there is no var-function.
- **The end of the input closes a `var(` left open.** `setProperty('color',
  'var(--x, var(--y)')` and `var(--x,` are kept by the browser through the
  setter (and refused by a rule, whose value carries the sheet's `}` after the
  name); the computed value follows too — `margin-left: var(--n` with no `--n`
  is 0px, `var(--n, 5px` is 5px — which the style attribute, `insertRule` and
  the sheet that ends in it now read like `setProperty`.
- **A `!` inside a block still open is part of the value**, and a
  `<declaration-value>` holds no top-level `!` or `;`: `var(--u, 3px
  !important` declares nothing, in the rule, the setter and the layout alike.
- **What a sheet leaves in an open function is no part of the value.** A `}`
  with nothing open, or a `;`, inside a `var(` that never closes makes the
  declaration invalid, which is what Chromium answers for `--x: var(--u, 3px }`
  (and what the computed `--x` reads: `""`).
- **`CSS.supports(property, value)` reads one declaration, the condition form
  reads a condition.** What the text leaves open is closed by the end of the
  input through the setter and the two-argument query
  (`CSS.supports('--x', 'calc[1px')` is true), while the condition form refuses
  a `[` or `{` left open (`(--x: calc[1px)` is false) and allows a `(` left open
  (`(--x: var(--u)` is true). Both doors ask the same declaration parser and
  differ only in what the outside of the text closes.

## 12. The ninth review's `tokens` page (13 December)

Nineteen hours after the eighth review the landing session's page `tokens`
crosses ten properties with thirty-five block, fallback, EOF, escape and
env-token shapes through a rule and the setter, with the declaration priority
and the computed value: 350 cases, 1,751 answers, 183 mended and **13 LOST**
on `b010a66`. Twelve were one shape through two doors and six properties, one
was a computed reading; all thirteen are mended at the head that answers this
review, and the page now reads 1,751 answers, **208 mended, 0 LOST**.

- **An `env()` fallback may hold a `var()`.** `width: env(foo,
  var(--missing))` is kept by Chromium 158 and by `main`, through the rule and
  the setter; the trial refused it because the env rule refused a `var()`
  anywhere in the function. Only a `var()` **before the first top-level
  comma** — where the variable's name stands — is refused (`env(var(--x))`,
  which the browser refuses), and one in the fallback is a substitution and
  the declaration is kept as written.
- **An escape that spells a delimiter inside a `var()` value is a token of
  the fallback, not the close of the `var(`.** `display: var(--missing,
  \29 red)` is kept by browser and `main` (`\29 ` is `)`), and its computed
  value is the initial `inline`: the substituted fallback `)red` is invalid at
  computed-value time. Decoding the escape before the scan turned the value
  into `var(--missing, )red)`, whose stray `)` refused the declaration and
  left the `div` at the UA's `block`. `css_decode_escapes` now keeps an escape
  that spells `(`, `)`, `[`, `]`, `{`, `}`, `;` or `!` as written in a value
  that holds a `var(`, while an escape that spells a name character still
  decodes (`color: v\61r(--x)` is `var(--x)`, kept and queried true).
- **A serialization difference is not a refusal.** Chromium reads
  `setProperty('color', 'v\61r(--x)')` back as the author wrote it; this
  engine and `main` read the decoded name `var(--x)`. It is the same declared
  `var()` function and the pin asks for that, not for the spelling.

## 13. The tenth review's 64 query lines (13 December)

The watch returned `776fba3` for 64 lines of 3,745 on the landing session's
`near` page, all of them `CSS.supports` answers, on the build alone on `main`
`57654dc`. In 44 the answer was not what the head's own rule and setter said of
the same pair, so no page exception could carry them; the other 20 were the
query saying what the engine's own parser said, and the parser was where they
had to be mended. The page now reads 3,745 answers, **1,271 mended, 0 LOST**
(201 differ), and `tokens` 1,751 answers, **232 mended, 0 LOST**.

Nine things were wrong, and each is a place where the engine's parser and
Chromium 158 part:

- **An escape decodes in the query's text.** `CSS.supports('color',
  'v\61r(--x)')` and `'\76 ar(--x)'` spell `var(--x)` and are true; the
  two-argument form read the text undecoded while the setter decoded it, which
  are 19 of the 64. `supports_declaration_text` decodes, and a comment is gone
  before the parse (`var(--x, /* ) */ red)` holds no close, `/*var(--x)*/ red`
  is `red`).
- **A `var()` the syntax does not allow is no custom property either.**
  Chromium refuses `--x: var()`, `var(x)`, `var(--x --y)`, `var(--x!important`,
  `var(--x;`, `env(var(--x))`, `url(var(--x))` and `url(x-var(--x))` in a rule
  and through the setter; a custom property's value was taken as any token
  sequence.
- **A `!` inside a block still open is no important flag.** `(--x:
  var(--u!important)` is false while `(--x: var(--u) !important)` is true; the
  query stripped the first `!` it met.
- **`url()` is one token and an unquoted one is a bad-url token** as soon as
  it holds a `(`, a `)`, a quote or a space: `content: url(x-var(--x))` is
  refused by every door, `content: url("var(--x)")` is kept, and a rule's
  `content: url(x }` carries the sheet's `}` inside the unclosed `url(`. The
  setter's `url(x` is closed by the end of the input and reads `url("x")`.
- **The word `var(` in a string is no function.** `background: "var(--x)"` is
  refused (a string is not an image) where a shorthand was kept whole on the
  text alone; `content: "var(--x)"` stays a declaration, a string being one.
- **A family name is an identifier sequence or a string**: `font-family: 1px`
  and `font-family: var (--x)` are refused, and `var/**/(--x)` forms no
  function.
- **The empty value alone is no declaration**: `CSS.supports('--x', '')` is
  false, `CSS.supports('--x', ' ')` is true, and `(--x: )` is true.
- **A comment is no part of a value**: `setProperty('font-family',
  '/*var(--x)*/ red')` keeps `red`, while a value holding a `var()` keeps its
  text as written (`var(--x/**/)` is kept so).

## 14. The escaped-token page (13 December)

The watch returned `a9e2b23` for a new neighbour built for the trial: 12
properties × 48 values with nested fallback blocks and functions, strings,
comments, escaped names and shapes left open at EOF, 3,457 answers with the
feature-query answers not set aside. 240 were lost. The page now reads 3,457
answers, **1,184 mended, 0 LOST** (206 differ), and the three pages that guard
it are unchanged: `near` 3,745 answers, **1,293 mended, 0 LOST**; `tokens`,
**234 mended, 0 LOST**; `var`, **510 mended, 0 LOST**; `sup3` 23,713 answers,
**72 mended, 0 LOST**.

- **An escape is one token of a declaration's text, not one character.** A
  `\)` or a `\]` inside a `var()`'s name closes nothing, in the query's
  declaration reader, in its condition reader and in the sheet's declaration
  builder alike: `var(--x\))` and `var(--x\])` are declarations, and
  `CSS.supports('(width: var(--x\))')` is true. The length of an escape is
  read (§4.3.1: up to six hex digits and one space), so `\28 ` is a
  parenthesis and not a bad-url.
- **A `var()` fallback's `[`, `(` and `{` are blocks of their own**, closing
  only with their own kind: `var(--x, [red]` and `var(--x, {red})` are
  declarations, `var(--x, [red)` is not.
- **A value that holds a `url()` keeps its escapes** where the engine decodes
  a declaration's value — a rule, a setter, a query — because an escaped
  space or parenthesis is content of the url token.
- **An unquoted url's content is read with its escapes decoded** and written
  inside quotes: `url(a\ b)` reads `url("a b")`, `url(a\28 b)` reads
  `url("a(b")`.
- **A comment inside an unquoted `url()` is content of the url token, not a
  comment**: `url(a/*q*/b)` is kept in a rule, through the setter, in a query
  and inside a `var()` fallback, and `content: url(/*x*/a)` reads
  `url("/*x*/a")`.

## 15. The port onto `main`'s parser (16 December)

`main` rewrote the same two files this phase lives in — `src/css/CssParser.cpp`
and `src/js/DomStyleBindings.cpp` — into a different implementation (a value
grammar per property, and no declaration validator hook, no `var()` scan, no
declaration-text reader), so from 14 December this head conflicted with `main`
and no watch could build it. The port takes `main`'s files and puts this
phase's question back on them:

- **`CSS.supports(p, v)` is the style layer's answer again.** The CSS layer
  takes a declaration validator when the style layer hands one over
  (`install_css_declaration_validator`), and `declaration_is_accepted` is
  `Block::set`: a feature query answers as a rule answers, which is what
  CSS Conditional Rules 3's "Definition of support" asks. `main`'s table is
  still the answer in a program that links the CSS layer alone.
- **A declaration's text is read before it is asked.** Escapes decode and
  comments go (`CSS.supports('color', 'v\61r(--x)')` is true;
  `var(--x, /* ) */ red)` is the fallback `red`), while a value that holds a
  `url()` keeps both.
- **A custom property's value is any token sequence but not every one**:
  `var()`, `var(x)`, `var(--x --y)` and `url(var(--x))` are refused, as the
  earlier parser refused them.
- **A `not` negates a `<supports-in-parens>`**, not a bare word:
  `(not garbage)` is false and keeps no block, and `not foo(bar)` is true.
- **A condition's declaration is a declaration**: `(width: calc(1px + ))` is
  false (an operator ends its arguments), and `(width: attr(x))`,
  `(size: a4)` and `(-webkit-box-flex: 1)` are true.

What this head reads, on `main` `97d3ec4`, Chromium 158: Junco's
escaped-token page, 3,457 answers, **2,305 graded, `main` 774 wrong, this head
629, 145 mended, 0 lost**. `make -j2 test`: 1,043 suites.

What is not yet carried over, and is the next work on this branch: the sheet's
value reader (a `url()`'s escapes and the comment inside an unquoted one,
fallback blocks closing by kind) and the setter's url read-back, which the
earlier head mended and `main` does not. Suite 922 now pins the wiring and the
reading of a condition's text, and no longer pins those value grammars: the
parts that pinned them went with the parser they were measured on, and they
come back with the mends, one part per mend.

## 16. Merged with `main` `311889ee`, 17 December

`main` moved from `97d3ec4` to `311889ee` (1,066 suites, 23 more than this
branch had measured) and the merge is clean: this head is `main`'s parser,
this phase's wiring, and `main`'s new work, with no conflicting line.

The table's row for the task this phase found (`The @supports property list is
kept by hand`) is not in "Open tasks" on this head: `AGENTS.md` is 80,447 bytes
on `311889ee`, over the 80,000 it may weigh, and `check_docs.py` fails a pull
request that grows it — the landing session's trimming is what makes room for
a row, and the task's file stays in `docs/tasks/` either way. It goes back in
the table when there is room for it.
