# An empty declaration block gets two spaces

**An empty declaration block gets two spaces** since Phase 853 ([phase](docs/phases/853-a-stylesheet-s-rule-list-inserted-and-deleted.md),
[finding](docs/findings/853-what-a-stylesheet-s-rule-list-is.md)): Phase 853 built the rule-list
differential — a `<style>` sheet's `cssRules`, each rule's `cssText`, `selectorText`, `style`, `type`,
index and parent, one write through `insertRule`/`deleteRule` and what it returned, and nine rules a
sheet cannot take and the error each threw — asked of this engine, jsdom 31.0.0 and Chromium 158.0.0
and graded only where the two references agree. They agreed on all 6,370 answers and this is one of
the six causes behind the 1,119 that disagree. Nothing is fixed yet.

`div { }` — a style rule with nothing in it — reads back `div { }` in both references and
`div {  }` here. One space is the separator between the selector and the block; two is this engine
writing the block open, the (empty) declaration list and the close each with a separator of its own.
CSSOM §6.4.6 serialises a style rule as the selector, `{`, a space, the declarations and `}` — an empty
declaration list contributes nothing, so nothing doubles. 39 answers, and the same double space is what
`p { ` would read back as in the group-rule cause above.

**Still open:** The style rule's serialiser, and the empty-block case with it: `p { }`, `p {}` and `p { }`
(the last two with whitespace inside) all read back `p { }` in both references, so the question is one
place in the serialiser rather than a parsing one.

## Files

`src/js/DomStyleBindings.cpp` (the rule serialiser)

## Described in

CSSOM §6.4.6 (serialise a style rule), §6.2 (serialise a declaration list),
`docs/findings/853-what-a-stylesheet-s-rule-list-is.md` (cause 6)

## Note

Phase 847's lane found the same serialiser doubling a space in a declaration it could not
parse; the corpus here shows it is the block's join rather than any one declaration.
