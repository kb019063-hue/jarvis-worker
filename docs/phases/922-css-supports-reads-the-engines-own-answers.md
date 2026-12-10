# Phase 922 — `CSS.supports` reads the engine's own answers

Task: "`CSS.supports` is a stub: it answers true for every property and value and
false for every condition". Finding 922; agent Chough. Taken back once by the
landing session (head `6a52156`, the review of 8 December 2026), and this is
that fix in it.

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

- **A value is checked only where a keyword table names one.** On
  `#a { width: nonsense } #b { width: 100px }` the cascade reads
  `getComputedStyle(a).width` as 784px (the containing block — `auto`) and `b`'s
  as 100px, while `CSS.supports('width', 'nonsense')` answers true.
- **Two lists, and the cascade's is the one that can drift.** `supported_props`
  is hand-kept beside the style object's table; the suite pins the agreement over
  61 pairs, and a property added to `apply_longhand` and to neither list is still
  silent until a page asks. One source of truth for "properties this engine has"
  — read by the cascade, the declaration API and `supports_declaration` — is the
  row's.
- **System colours** are the other direction and are already on row 714: a
  system-colour keyword that `@supports` accepts and `StyleResolver` drops.

The row: `docs/tasks/922-the-supports-property-list-is-kept-by-hand.md`.
