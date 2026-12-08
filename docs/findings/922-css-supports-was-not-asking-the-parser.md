# `CSS.supports` answered from its own argument list, and the engine's list of properties it had was behind the cascade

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
took the wrong branch in both directions, and a page that did both got an
engine whose script API disagreed with its own cascade.

**Why it is one evaluator or none.** CSSOM §3.2 defines `CSS.supports()` over
the `<supports-condition>` of CSS Conditional Rules 3 §3: the one-argument form
*is* the at-rule's prelude, and the two-argument form is the same grammar around
one declaration. The engine had `CssParser::evaluate_supports_condition`, which
decides whether an `@supports` block applies; the binding was a second
implementation that had never been introduced to the first. Phase 922 makes the
binding call `CssParser::supports_condition` — a stateless front door to that
evaluator — for both forms, so the two surfaces cannot answer differently for
one declaration. The suite pins the agreement itself (both script forms and the
cascade, over nine `(property, value)` pairs), not a table of expected answers
copied from anywhere.

**The `not` that was true when nothing parsed.** `evaluate_supports_condition`
treated everything after a leading `not` as a condition and negated it. Text
that parses to nothing evaluates to false, so `not garbage` was true — and
`@supports not garbage { … }` applied in an engine that could not read a word
of it. Conditional Rules 3 §3.1 is explicit that `not` takes a
`<supports-in-parens>`; the branch now refuses anything that is not `(`- or
`selector(`-led, in the prelude and in the script alike.

**The second bug the first one was hiding.** Answering honestly turned the
evaluator on declarations it had never been asked about, and it was wrong about
28 of them: `supports_declaration`'s `supported_props` set had 143 names and was
missing 28 of the 147 declarations `StyleResolver::apply_longhand` reads —
`background-clip`, `text-indent`, `grid-auto-columns`, `grid-auto-rows`,
`grid-auto-flow`, `grid`, `grid-template`, `caption-side`, `table-layout`,
`direction`, `unicode-bidi`, and the four `-webkit-` flex aliases among them. For each, the cascade applied the declaration and both `@supports` and
`CSS.supports` said the engine did not support it.

WPT found it: the CSS Grid computed-value tests gate every subtest on
`assert_true(CSS.supports(property, specified), …)`
(`css/support/computed-testcommon.js`), and with the stub fixed the run fell
from 9570/9824 to 9497/9824 — 73 subtests in five files in
`css/css-grid/parsing/`, none of them listed, all of them the feature-test
answering false for a property the engine paints. The set now holds every
declaration the cascade reads, and WPT is 9570/9824 with 0 unlisted.

**The measurement that pinned the stub.** With the binding put back and the test
binary relinked, `tests/suites/922-css-supports-reads-the-engines-own-answers.cpp`
fails at line 86 on `!supports("display", "nonsense")`; with the `not` branch put
back it fails at line 122 on `!supports_condition("not garbage")`; with the
property-list additions removed it fails at line 99 on
`supports("background-clip", "text")`. Each was a separate build.

**Seen and not fixed here** — neither is new, both are one row,
`docs/tasks/922-the-supports-property-list-is-kept-by-hand.md`:

- The list is hand-kept and there are three of them: `supported_props` here,
  `known_properties()` in `src/js/DomStyleBindings.cpp`, and the branches of
  `StyleResolver::apply_longhand`. It drifted 28 names behind the cascade and
  only a corpus noticed; nothing keeps it true.
- A value is checked only where `css_keyword_value_is_valid` has a keyword table
  for the property. On `#a { width: nonsense } #b { width: 100px }` the cascade
  computes `a` 784px (`auto`) and `b` 100px, and `CSS.supports('width',
  'nonsense')` says true.

And one already on row 14: `getComputedStyle` reads a stylesheet whose
`@supports` blocks are flattened into their children
(`docs/tasks/853-a-group-rule-is-serialised-on-one-line.md`), so it is not the
oracle for this phase's answers; the suite asks `DocumentStyles::build_resolver`
instead.

Task: the row this phase adds,
`docs/tasks/922-the-supports-property-list-is-kept-by-hand.md`. Phase:
`docs/phases/922-css-supports-reads-the-engines-own-answers.md`.
