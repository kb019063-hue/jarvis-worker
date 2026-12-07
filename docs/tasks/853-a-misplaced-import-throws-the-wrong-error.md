# A misplaced `@import` throws the wrong error

**A misplaced `@import` throws the wrong error** since Phase 853 ([phase](docs/phases/853-a-stylesheet-s-rule-list-inserted-and-deleted.md),
[finding](docs/findings/853-what-a-stylesheet-s-rule-list-is.md)): Phase 853 built the rule-list
differential — a `<style>` sheet's `cssRules`, each rule's `cssText`, `selectorText`, `style`, `type`,
index and parent, one write through `insertRule`/`deleteRule` and what it returned, and nine rules a
sheet cannot take and the error each threw — asked of this engine, jsdom 31.0.0 and Chromium 158.0.0
and graded only where the two references agree. They agreed on all 6,370 answers and this is one of
the six causes behind the 1,119 that disagree. Nothing is fixed yet.

`insertRule('@import "x.css";', sheet.cssRules.length)` — an `@import` after other rules — throws
in all three implementations, and all three are right to refuse it. But refusing it is not a syntax
error: the rule parses, and CSSOM §6.4.2 says the insertion is refused with a
**`HierarchyRequestError`** because an `@import` may only precede the other rules. Both references
throw that; this engine throws `SyntaxError`, so a page that catches one name and not the other —
`e.name === 'HierarchyRequestError'` is the documented way to tell "wrong place" from "not a rule" —
takes the wrong branch here. 200 answers.

**Still open:** The refusal path of `insertRule`: which of CSSOM's three errors a text gets, by the same order
the specification gives them (`SyntaxError` for a text that does not parse, `HierarchyRequestError`
for one that parses but may not go there, `IndexSizeError` for an index past the end). The corpus asks
the first two; `IndexSizeError` — `insertRule(text, length + 1)` — is one more question of the same
shape and wants adding when the path is touched.

## Files

`src/js/DomStyleBindings.cpp` (`insertRule`'s refusals)

## Described in

CSSOM §6.4.2 (`insertRule` and the errors it throws), CSS Syntax 3 §5.4,
`docs/findings/853-what-a-stylesheet-s-rule-list-is.md` (cause 3)

## Note

The engine's `@import` handling for a `<style>` element is separate and already refuses a
misplaced one; the question here is which error the *script* path reports.
