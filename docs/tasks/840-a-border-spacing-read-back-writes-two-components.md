# A `border-spacing` read back writes two components where the references write one

**Found in [Phase 840](../phases/840-a-zero-length-is-read-back-with-its-unit.md) while measuring
the zero-length row** (`docs/tasks/806-a-zero-length-is-read-back-0.md`), and left open because it
is a different cause: the read-back's shape, not the zero's unit. **Done in
[Phase 907](../phases/907-a-one-component-border-spacing-reads-back-one-component.md)**
([finding](../findings/907-the-read-back-doubled-a-single-component.md)).

One component reads back one (`5px` is `5px` in both references, where this engine read
`5px 5px`), two read back two (`5px 3px`), and the two read back one when they carry the same
canonical text in the declaration (`3px 3px` is `3px`, `0 0px` is `0px`) or resolve to the same
pixels in the computed value (`1em 16px` is `16px`). A zero length reads with its unit (`0` and
`0 0` are `0px` in both references — their answer, whatever the standard's own serialisation
says — and `0em 0px` keeps two in the declaration). The grammar refuses a negative length, a bare
number, a percentage, a colour and a third component whole; a negative term inside a `calc()` is
stored and clamps to zero at computed. A `table`'s UA `2px 2px` reads `2px`, and the property
inherits the computed value.

**Still open, of what this row's measurements touched:** nothing of the component count. Two
neighbouring rows hold the rest, and Phase 907's suite names both and pins them out:

- the declaration's echo of a many-term `calc()` (`docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md`);
- a `var()` or `env()` computed to the text that was written ("`var()` is answered as the text
  that was written").

## Described in

CSS Backgrounds 3 §2.6 (`border-spacing`), CSS Table 1 §15 (its computed value),
[Phase 907](../phases/907-a-one-component-border-spacing-reads-back-one-component.md)
