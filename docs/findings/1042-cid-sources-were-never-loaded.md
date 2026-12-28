# Finding 1042 — CID-keyed CFF sources were never loaded

## What was wrong

Phase 995 refused every CFF whose Top DICT carried `ROS` — the marker of a
CID-keyed face — with a recorded reason, and the reason was honest: a
CID-keyed face has no Top DICT Private DICT (the Private DICTs live per
Font DICT of the FDArray, and an FDSelect maps each glyph to its FD), so the
name-keyed parse path could not read it. The cost fell on professional CFF
webfonts: anything a font pipeline keys by CID failed `load_memory` and the
page painted the fallback glyph, behind CSS source hints the engine's own
layer admitted. The task row (`docs/tasks/652-woff2-and-cff-webfonts.md`)
had carried "CID-keyed CFF ... remains open" since 995 landed.

## What changed

Phase 1042 replaces the blanket refusal with a parse of the CID structures
the specification requires: the FDArray INDEX of Font DICTs, each with its
own table-relative `Private [size, offset]`, its own Private-relative
`Subrs`, and an optional FontMatrix override; the FDSelect in format 0
(`numGlyphs` FD bytes) or format 3 (contiguous `(first, fd)` ranges plus a
sentinel equal to `numGlyphs`); and refusal-with-reason for anything the
spec does not allow — an FDSelect format nobody knows, a sentinel that
disagrees with `numGlyphs`, an FD the FDArray does not have, a Private DICT
outside the table, a Subrs INDEX outside its Private DICT, a face with ROS
and neither FDArray nor FDSelect (995's refusal fixture, still refusing).
The interpreter now executes each glyph with its FD's subroutines, bias and
matrix — the face's own for a name-keyed CFF, the FD's for a CID-keyed one —
so rasterization, layout, painting and caching stay the existing machinery,
and the 995 caps guard every FD alike.

## Verification

Byte-assembled fixtures validated by fontTools 4.69.1's CFF reader (an
oracle that is not the engine), a browser-level pixel check and a unit
suite:

```sh
python3 tests/font/1042-make-cid-fixtures.py          # 16 fixtures + oracle
python3 tests/font/1042-check-cid-render.py --binary build/litebird
# CID Ahem == TrueType Ahem page; two-FD/WOFF/WOFF2 CID == name-keyed page
make suite SUITE=tests/suites/1042-cid-cff-webfonts.cpp
```

The suite grades the one-FD CID face, the name-keyed 995 face and the
TrueType twin byte-identical at the graded sizes, the two-FD face identical
under either FDSelect format, Ahem CID byte-identical to the TrueType Ahem
across printable ASCII, per-FD subroutines and per-FD FontMatrix by their
arithmetic, and an eight-file refusal corpus against refusal -- the six
malformed CID structures, 995's ROS-alone face, and the subr-bomb face,
whose self-calling FD subroutine cannot be run to its end and refuses the
face whole, as the browser's webfont sanitizer refuses it: its validator
executes every glyph's charstring at load, and the first failure refuses
the font whatever else the face could still draw. Every glyph's charstring
of a CID-keyed face is validated at load for that reason; a name-keyed face
keeps the 995 contract (its bomb fixture loads and the burning glyph draws
nothing -- the browser refuses it, and that row is #995's ground). The
first faces from the world tried here taught a second lesson: the Top DICT
must ignore the operators it does not read (TN 5176 section 4), because
real faces carry Notice, FullName, XUID and the CID keys, and refusing
those refused both Noto Sans CJK subsets the sanitizer's own corpus
harvests; with the operators ignored, both subsets load and their mapped
glyph rasterizes within a pixel of fontTools' independent bounds. The
world faces taught a third lesson, and it is not a font one: the line box
must take its half-leading from the box's own used line-height (CSS 2.1
section 10.8.1), not from the painter's 1.25em ink box -- with
`line-height: 1` the subsets' 0.88em ascent put the old baseline at 1.005em
and the span measured 12.06px at a 12px font, where the browser measures
12. The baseline offset is one shared answer now (`css_baseline_offset`),
asked by layout's strut, the fragment's paint command and the text
decorations alike, so the three cannot drift apart. One tool
limitation is recorded
rather than hidden: fontTools 4.69.1 reads a Font DICT's FontMatrix operand
but applies only the Top DICT's when drawing, so the matrix fixture is
graded against the TrueType twin's doubled bounds plus an operand assertion,
not against a fontTools pixel oracle.
