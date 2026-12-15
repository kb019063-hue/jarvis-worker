# 1119. Cascade kept rules whose `:not()` held a non-selector and matched them with a literal fallback

Reproducing Row 161 (`docs/tasks/1116-a-rule-whose-not-holds-no-selector-still-styles.md`)
against Chromium `158.0.0` showed a parser-and-matcher split between
`DomStyleBindings` (`sheet.cssRules`, `querySelector`, declaration-backed
computed properties) and `CssParser` + `StyleResolver` (the cascade queried by
layout properties such as `getComputedStyle(el).width`):

1. **`CssParser::parse_simple_selector` only flagged a subset of invalid
   functional pseudo-classes**:
   It only set `m_backdrop_invalid = true` when `SelectorList::parse(compact_arg)`
   succeeded while `SelectorList::parse(":" + pseudo_name + "(" + compact_arg + ")")`
   failed (specifically `::backdrop` or `p::before` inside `:not()`/`:has()`).
   When `compact_arg` was empty or was itself not a selector (`:bogus`, `:has()`,
   `:has(:bogus)`, `:has(:has(span))`, `:has(p::before)`, `div:nth-child(1 of :bogus)`,
   `:lang("en")`, `:host(.a, .b)`, `div#`, `div.`, `[bad=]`, `> p`),
   `SelectorList::parse(compact_arg)` returned `false`, leaving `compiled_arg`
   null and `sel.invalid` `false`, so `CssParser::parse_rule()` kept the rule in
   `sheet.rules`. The same gap affected invalid `:has(...)`, `:nth-[last-]child(... of ...)`,
   `:lang(...)`, `:host(...)`, unknown pseudo-classes/elements (`:bogus`, `::bogus`),
   bare functional pseudo names (`:not`, `:has`), empty `#`/`.`, unclosed `(`/`[`,
   and leading/consecutive/trailing combinators.
2. **`StyleResolver::matches_simple_selector` evaluated uncompiled `:not()` and
   `:host()` with a dummy `SimpleSelector`**:
   When `pc.compiled_arg` was null and `SelectorList::parse(arg)` returned `false`,
   `:not()` fell back to constructing `SimpleSelector sub_sel; sub_sel.tag_name = arg;`.
   Because no HTML element has tag name `:bogus` or `:has(p::before)`, `:not(arg)`
   evaluated `true` on every `<div>` and applied `width: 7px`. Meanwhile,
   `:nth-[last-]child(... of ...)` lacked `pc.compiled_arg` and passed `"1 of p"` to
   `match_nth_formula` (matching nothing), and `:focus-visible`, `:dir()`,
   `:host-context()`, and `:state()` fell off the pseudo-class `if/else` chain
   and returned `true`.

Phase 1119 validates functional and non-functional pseudo-classes, empty `#`/`.`,
brackets, and combinators in `CssParser` against `SelectorList::parse`, compiles
`:nth-[last-]child(... of ...)` arguments (`1` class + inner specificity), removes
the literal fallback inside `StyleResolver` for `:not()` and `:host()`, evaluates
`:dir(ltr)` / `:dir(rtl)` from the nearest HTML `dir` attribute (including across
shadow boundaries) while rejecting non-directionality arguments, gates
`:focus-visible` on focus and `:state()` to `false`, leaves `:host-context()` as
`main` has it, and preserves suite `776`'s `::backdrop span, dialog::backdrop`
contract and existing `nth-child(+ 2n + 1)` / `a:visited` expectations. See
[Phase 1119](../phases/1119-invalid-selector-in-rule-drops-from-cascade.md).
