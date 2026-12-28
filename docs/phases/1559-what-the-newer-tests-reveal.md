# Phase 1559: What the newer WPT files reveal, now that they are vendored

- **Task:** What the newer WPT files reveal, now that they are vendored (row 3 of Open tasks).
- **Files:** `src/js/DomStyleBindings.cpp`, `src/js/DomNodeBindings.cpp`, `tests/wpt/expected-failures.txt`, `Makefile`.

## The fixes

1. **`flex-negative-number-accepted` and `flex-component-after-length-accepted`:**
   In `src/js/DomStyleBindings.cpp`, the flex shorthand parser (`flex_number`) now refuses negative values for `<flex-grow>` and `<flex-shrink>`, as required by CSS Flexbox. Additionally, the shorthand's part iteration checks the component order so that a `<length>` basis is no longer accepted in the middle of two numbers (which splits the `[ <'flex-grow'> <'flex-shrink'>? ]` group, producing an invalid declaration).

2. **`normalize-descendants-after-siblings`:**
   In `src/js/DomNodeBindings.cpp`, `normalize_subtree` now iterates over Text node descendants in a single pass according to tree order, processing a node's contiguous text siblings before moving to the next. This matches the specification's depth-first algorithm (DOM Standard) where descendants are processed properly, generating character data mutation records in the correct sequence rather than eagerly merging an entire parent's text siblings first.

## Deferred work
`grid-resolved-tracks` (177+ rows) is left open as it requires extensive work on the grid computed-value path.

## Gates
`make wpt` floor raised by 9 (5 flex-negative, 3 flex-component, 1 normalize).
