# A nested at-rule in a style rule is dropped with its block

Found 21 December 2026, in the task Phase 1120 left open
(`docs/tasks/1120-nested-at-rules-in-a-style-rule-are-dropped.md`), on `main`
at `85b1881`, measured against Chromium 158.0.0. Fixed in Phase 1322.

## The defect

An at-rule written inside a style rule applied nothing. The three forms a
page writes every day:

    .p { width: 40px; height: 40px; @media (min-width: 1px) { background: blue } }
    .p { width: 40px; height: 40px; @supports (width: 1px) { background: lime } }
    .p { width: 40px; height: 40px; @container (min-width: 400px) { background: black } }

and a nested rule inside one:

    .p { width: 40px; height: 40px; @media (min-width: 1px) { .c { background: red; width: 10px; height: 10px } } }

Every one of them left the element untouched: `getComputedStyle` read the
initial value where Chromium read the declared one, and `--dump-layout` laid
the child out at its parent's width. The block was dropped whole, in both
cascades.

## Why

Phase 1120's gate for a nested item asked one question — is there a `{` before
any `;` or `}`? — and then treated the prelude as a selector list. A prelude
that begins with `@` resolves to no selector, and the code that reads the
nested block keyed on the resolved selectors being non-empty. The block's
contents were parsed against an empty nesting parent and every rule in them
resolved to nothing; the holder discarded the lot. In the script-facing parser
the prelude failed `SelectorList::parse` outright and the loop skipped the
block without looking inside it. The two parsers failed in two places and
agreed on seeing nothing — which is also why one fix alone could not have
shown: the suite of Phase 1120 asks both.

What the two parsers already knew how to do was ask the condition. The top
level of a stylesheet has done it since the beginning: `@media` queries ride
on every rule inside the block (`Rule::media_queries`, outermost first, each
applying), `@container` preludes likewise, and `@supports` is asked when the
sheet is parsed. A nested at-rule needs the same three answers and one thing
more: its contents are the rule that holds it's. CSS Nesting writes the
equivalence down — `S { @media Q { D } }` is `@media Q { S { D } }` with the
nesting context kept — so the block's declarations are declarations of `S`
and its nested rules select within `S`, all gated on the condition.

## The shape of the fix

The condition reaches the flattened rules rather than the block staying a
group: in the layout parser each rule made from the at-rule's block carries
the query in the same vectors a top-level `@media` fills, and in the CSSOM
the at-rule stays a group rule of the sheet's own kinds, nested where it was
written, with the cascade asking it at any depth. Both keep source order by
the same device: a run of declarations after a nested item is a declarations
rule of its own at its place (CSS Nesting's nested declarations rule), so a
declaration written after a nested `@media` beats what the query brings and
one written before it does not. `cssRules` still counts the rule that holds
the nesting alone.
