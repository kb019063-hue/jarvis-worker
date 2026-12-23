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

Phase 891 serializes recognized attribute values as double-quoted CSS strings
in `selectorText` and `cssText`, without changing matching. It measured that
Chromium quotes unquoted identifier values but jsdom 31 retains them, correcting
the earlier conjecture that both quoted them. Twelve rule-list answers healed;
the other two of the 14 were group-rule formatting. See
[phase 891](docs/phases/891-attribute-value-serialization.md).

Phase 1047 writes the spacing of an attribute selector as CSSOM serialises
the parsed selector: no space inside the brackets, around the matcher or before
a flag, and a presence test as `[name]` ([phase](../phases/1047-an-attribute-selector-keeps-its-spacing.md)).

Phase 1236 applies CSS Syntax preprocessing to selector parsing and the
CSSStyleRule serializer: CRLF, CR and form feed become LF, and NULL becomes
U+FFFD ([phase](../phases/1236-css-selector-newline-preprocessing.md),
[finding](../findings/1236-selector-input-skipped-css-syntax-preprocessing.md)).

Phase 1252 handles CSS comments in selector parsing and CSSOM serialization,
including comments in attribute selectors and literal comment-looking text in
quoted values ([phase](../phases/1252-css-comments-in-selector-input.md),
[finding](../findings/1252-comments-in-selector-input-were-not-handled.md)).

Phase 1264 resolves declared namespace prefixes on attribute selectors,
compares their namespace URIs during matching, and serializes an explicit
empty prefix as an unprefixed attribute name ([phase](../phases/1264-attribute-selector-namespace-resolution.md),
[finding](../findings/1264-attribute-selector-namespaces-were-not-resolved.md)).

**Still open:** the value pass is deliberately not a complete selector
serializer. The references disagree on unquoted values and on the tested `s`
flag; investigate these separately before changing the chosen Chromium/CSSOM
behavior. Attribute-name case is not a known divergence: Phase 1047 measured
that the engine preserves it, as CSSOM does.

## Files

`src/js/DomStyleBindings.cpp` (the selector serialiser), `src/dom/Selector.cpp`

## Described in

CSSOM §6.4.6 (serialise a selector), CSS Syntax 3 §5.5,
`docs/findings/853-what-a-stylesheet-s-rule-list-is.md` (cause 7)

## Note

Phase 847 recorded the same keeping-the-source-text for a declaration's string value (its cause
2) and Phase 814 for `quotes`; a selector is the third place the same serialiser is owed.
