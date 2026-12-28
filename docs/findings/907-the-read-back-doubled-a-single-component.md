# The read-back doubled a single component, and a grammarless value was echoed with it

Phase 907's `border-spacing` row, in the mechanism.

`resolved()`'s `border-spacing` branch (in `src/js/DomStyleBindings.cpp`)
started from "two lengths, also when one was written": a single component was
copied into both slots (`5px` read `5px 5px`), and each slot was resolved
with `length_px` — which parses a number and a unit and nothing else, so a
bare `0` failed the resolution and the **written text** was echoed (`0` read
`0`, `0 0` read `0 0`), a pair holding a `calc()` failed the same way, and a
negative length simply resolved to its pixels.

Behind it, `border-spacing` had no entry in `property_rules()`, so
`normalize_value` never saw the declaration: nothing was refused (a `-5px`,
a `50%`, a `red` and a third component all stored), and nothing was
canonicalised (`5.0px` stayed `5.0px`, `3px 3px` stayed two). The one rule
that governs the shape is the pair's own: the two references write one
component back when the two carry the same canonical text in the declaration
(`3px 3px` is `3px`) or resolve to the same pixels in the computed value
(`1em 16px` is `16px`), and a zero length keeps its unit either way (`0` is
`0px`, `-0em` is `0em` in the declaration and `0px` computed).

Two seams the fix turns on:

- the declaration's canonicalisation and the read-back's resolution are
  **different collapses**: `0em 0px` keeps two components in the declaration
  (`0em` ≠ `0px` as text) and computes one (`0px` = `0px` as pixels). A fix
  that collapses in one place for the other's reason disagrees on this case.
- a negative term **inside** a `calc()` is not a negative length: both
  references store `calc(-5px)` and clamp only at computed (`0px`), where a
  written `-5px` refuses the declaration whole. The refusal is per component,
  on the literal, at store time.

`normalize_length` wrote a zero with its sign (`-0px`); `px_text` had long
drawn the line (`-0` is `0`) and the references read `0px` of every
declaration of `-0px`. The two formatters now draw the line in the same
place.
