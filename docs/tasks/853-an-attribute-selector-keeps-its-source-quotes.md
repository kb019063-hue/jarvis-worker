# An attribute selector keeps its source quotes

**An attribute selector keeps its source quotes** since Phase 853 ([phase](docs/phases/853-a-stylesheet-s-rule-list-inserted-and-deleted.md),
[finding](docs/findings/853-what-a-stylesheet-s-rule-list-is.md)): Phase 853 built the rule-list
differential — a `<style>` sheet's `cssRules`, each rule's `cssText`, `selectorText`, `style`, `type`,
index and parent, one write through `insertRule`/`deleteRule` and what it returned, and nine rules a
sheet cannot take and the error each threw — asked of this engine, jsdom 31.0.0 and Chromium 158.0.0
and graded only where the two references agree. They agreed on all 6,370 answers and this is one of
the six causes behind the 1,119 that disagree. Nothing is fixed yet.

`[data-x='1'] { color: red }` reads back `[data-x="1"] { color: red; }` in both references — CSSOM
§6.4.6 serialises an attribute selector's value as a double-quoted string — and `[data-x='1'] { color:
red; }` here, keeping the character the page wrote. The selector's `selectorText` differs the same way,
which is what a script that compares or re-inserts a rule's text sees: 14 answers.

**Still open:** The attribute selector's serialiser: the quotes, and the cases around them — an identifier value
(`[data-x=one]` reads back `[data-x="one"]` in both references, since CSSOM quotes an attribute value
either way), an escape inside the value, and a namespace prefix. The corpus holds the single-quoted
value; the rest want measuring before they are claimed.

## Files

`src/js/DomStyleBindings.cpp` (the selector serialiser), `src/dom/Selector.cpp`

## Described in

CSSOM §6.4.6 (serialise a selector), CSS Syntax 3 §5.5,
`docs/findings/853-what-a-stylesheet-s-rule-list-is.md` (cause 7)

## Note

Phase 847 recorded the same keeping-the-source-text for a declaration's string value (its cause
2) and Phase 814 for `quotes`; a selector is the third place the same serialiser is owed.
