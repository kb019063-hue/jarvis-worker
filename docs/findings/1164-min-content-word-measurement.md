# Min-content used byte count instead of shaped advances

**Finding 1164.** A 0.55em-per-byte estimate made intrinsic widths depend on
UTF-8 byte length rather than the actual font and its glyph advances. Phase
1164 measures shaped words using the same font options as the max-content
pass; the 30px-parent monospace `host` float moves from 35.2px to 38.53px,
matching Chromium 158. The accompanying browser pages mend 2,638 readings
with no losses across 20,979 readings on main `97d3ec4`. The initial head
was returned for repeated shaping cost; a bounded cache of short measured runs,
invalidated on font-registry or fallback changes, addresses the measured
relayout slowdown. Lander's 3,224-reading width page still loses none.

This does not solve all intrinsic or line breaking. In particular, break-all
and anywhere affect the new minimum width but not actual line breaking; Unicode
breaks, nowrap/pre whitespace, inline boundaries and flex automatic minima
remain incomplete. See the phase for commands and an observable height gap.

Phase: `docs/phases/1164-measure-min-content-words.md`.
Task: `docs/tasks/990-the-widest-word-is-estimated-at-0-55em-a-character.md`.
