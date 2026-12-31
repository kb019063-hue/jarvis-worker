# Finding 1683: Initial-value properties with no grammar entry

The properties `counter-increment`, `counter-reset`, `quotes`, `will-change`, `contain`, `overflow-anchor`, `text-underline-position`, and the `font-variant-*` family (such as `font-variant-caps`, `font-variant-ligatures`, `font-variant-numeric`, `font-variant-east-asian`, `font-variant-position`, `font-variant-emoji`, `font-variant-alternates`) were on the engine's initial-value list but lacked a grammar entry in `src/css/CssParser.cpp` and `src/js/DomStyleBindings.cpp`. This allowed them to accept arbitrary text like `"nonsense"` which did not match their specifications and prevented them from correctly computing their initial values on invalid inputs.

By providing explicit parsing routines for these properties, they now strictly accept values conforming to their specified grammars, rejecting anything invalid and properly defaulting.
