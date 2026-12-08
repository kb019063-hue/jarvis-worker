# Phase 922 — `CSS.supports` reads the engine's own answers

Task: "`CSS.supports` is a stub: it answers true for every property and value and
false for every condition". Finding 922; agent Chough.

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

Measured with `build/litebird --run-js` (the six of them):

| asked | before | after |
| :--- | :--- | :--- |
| `CSS.supports('display', 'grid')` | true | true |
| `CSS.supports('display', 'nonsense')` | true | **false** |
| `CSS.supports('bogus-prop', '1')` | true | **false** |
| `CSS.supports('color', '')` | true | **false** |
| `CSS.supports('(display: grid)')` | false | **true** |
| `CSS.supports('(display: nonsense)')` | false | false |
| `CSS.supports()` | — | `TypeError` |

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
  could not read a word of it, and `CSS.supports('not garbage')` agreed with it.
  Anything after `not` that is not `(`- or `selector(`-led now answers false
  (and so does the at-rule).
- **The property list was 28 names behind the cascade.** `CSS.supports` asking
  the real evaluator made a hole visible that the stub had been covering:
  `supports_declaration`'s `supported_props` set had 143 names, and 28 of the
  147 declarations `StyleResolver::apply_longhand` reads were not in it — among them
  `background-clip`, `text-indent`, `grid-auto-columns`, `grid-auto-rows`,
  `grid-auto-flow`, `grid`, `grid-template`, `caption-side`, `table-layout`,
  `direction` and the four `-webkit-` flex aliases. A declaration the cascade
  applies was one `@supports` and `CSS.supports` said no to.
  - It was found by the check, not by reading: with the stub fixed and the list
    as it was, `make wpt` fell from 9570/9824 to **9497/9824**, 73 subtests
    failing and none of them listed. Five files, all in `css/css-grid/parsing/`,
    all gated on `assert_true(CSS.supports(property, specified), …)` in
    `css/support/computed-testcommon.js` — the subtests could not run because
    the feature-test said the property was not supported.
  - The set now holds every declaration `apply_longhand` reads, the shorthands it
    expands, and the compatibility names the cascade reads as their standard
    properties (`-webkit-align-content`, `-webkit-background-clip`, …). `make wpt`
    is 9570/9824 with 0 unlisted again.

## 3. What is deliberately unchanged

- **The value grammar.** A listed property accepts any non-empty value unless
  `css_keyword_value_is_valid` has a keyword table for it. `CSS.supports('width',
  'nonsense')` and `CSS.supports('grid-template-rows', 'repeat(2, nonsense)')`
  are true, and the cascade drops both. This phase did not give every property a
  grammar; it made the answers come from one place. Section 5, and the task row,
  say what is left.
- **The at-rule's own reading of the list.** `@supports` and `CSS.supports` share
  `supports_declaration`, so widening it for the script widened the block that
  applies too — `@supports (background-clip: text)` was false in Phase 904 and is
  true now, which is the same fact seen from the other surface, not a second
  change.
- **`getComputedStyle`.** It still reads a sheet whose `@supports` blocks are
  flattened into their children (the group-rule object model, row 14 of the
  table, `docs/tasks/853-a-group-rule-is-serialised-on-one-line.md`, open). The
  suite therefore asks the layout cascade — `DocumentStyles::build_resolver` — and
  not `getComputedStyle`; that disagreement is older than this phase and is said
  in the finding rather than pinned as an answer.
- **No new interface.** No `CSSOMString` overloads, no `matchMedia` work, no
  `document.styleSheets` change.

## 4. Verification

- `make -j2 all`: exit 0. `make -j2 test`: **889/889 suites** pass (888 on
  `main` after the merge below: this phase adds the 889th), 114 cross-origin
  checks, 0 failures.
- `main` moved eleven pull requests ahead while this was open; it was merged and
  every line below was re-run on the merged tree.
- `make -j2 asan-suite SUITE=tests/suites/922-css-supports-reads-the-engines-own-answers.cpp`:
  PASSED.
- **The suite fails on each reverted hunk, in its own build** — three hunks, three
  controls, the test binary relinked each time:
  - the binding put back to `args.size() >= 2 && !to_str(args[1]).empty()`:
    `922-…cpp:86: Assertion '!supports("display", "nonsense")' failed`;
  - the `not` branch put back to negating what follows it:
    `922-…cpp:122: Assertion '!supports_condition("not garbage")' failed`;
  - the property-list additions removed:
    `922-…cpp:99: Assertion 'supports("background-clip", "text")' failed`.
- The corpora, before → after, all at their baseline:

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

- `make diff-xml` is not run here: it needs `lxml`, which this sandbox does not
  have. `make fuzz` is CI's.

## 5. What is still open

- **The list is kept by hand.** Nothing makes a property that `apply_longhand`
  learns appear in `supported_props`; it drifted 28 names behind and only a
  corpus noticed. The row this phase adds
  (`docs/tasks/922-the-supports-property-list-is-kept-by-hand.md`) is that: one
  source of truth for "properties this engine has", read by the cascade, the
  declaration API (`known_properties()` in `src/js/DomStyleBindings.cpp`, which is
  a third list) and `supports_declaration`.
- **A value is checked only where a keyword table names one.** On the page
  `#a { width: nonsense } #b { width: 100px }` the cascade reads
  `getComputedStyle(a).width` as 784px (the containing block — `auto`) and `b`'s
  as 100px, while `CSS.supports('width', 'nonsense')` answers true. The same row
  holds that: the answer is a property name and a non-empty value, not the
  property's grammar.
- **System colours** are the other direction and are already on row 714: a
  system-colour keyword that `@supports` accepts and `StyleResolver` drops.
