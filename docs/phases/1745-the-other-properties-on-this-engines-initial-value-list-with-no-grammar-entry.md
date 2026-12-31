# Phase 1745: The other properties on this engine's initial-value list with no grammar entry

Added dedicated parsing logic for properties that were falling back to accepting any text:
`counter-increment`, `counter-reset`, `quotes`, `will-change`, `contain`, `overflow-anchor`, `text-underline-position`, and the `font-variant-*` family (such as `font-variant-caps`, `font-variant-ligatures`, `font-variant-numeric`, `font-variant-east-asian`, `font-variant-position`, `font-variant-emoji`, `font-variant-alternates`). 

Now these properties correctly reject invalid inputs per their specifications and fallback to their initial values when required.

## Files
`src/css/CssParser.cpp`, `src/js/DomStyleBindings.cpp`, `docs/tasks/1248-orphans-and-widows-are-integers-with-a-floor.md`

## Described in
Task 141 (Phase 1248 follow-up).
