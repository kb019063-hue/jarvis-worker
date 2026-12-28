# Finding 1047 — the spacing of an attribute selector was kept

A CSSStyleRule's `selectorText` and `cssText` returned an attribute selector's
spacing as written: spaces inside the brackets, around the matcher, before a
flag, and in a presence test. CSSOM serialises the parsed selector, so those
spaces are not part of the text. Phase 1047 writes each recognised attribute
selector from its parts, with a presence test as `[name]`, the value quoted as
in Phase 891, and a flag after one space. Matching is unchanged.

The reference browsers were not available in the sandbox, so the spacing rule
rests on CSSOM and not on a two-reference measurement. The flag is written in
lower case; the spec does not fix the case, and this is a choice, not a measured
result.

Suite `tests/suites/1047-an-attribute-selector-keeps-its-spacing.cpp`.
