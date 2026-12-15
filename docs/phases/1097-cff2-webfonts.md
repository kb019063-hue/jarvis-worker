# Phase 1097 — CFF2-variable webfonts render their default master

Task: the CFF2 slice of AGENTS row "WOFF2 and CFF webfonts remain unsupported
(Phase 652)" (`docs/tasks/652-woff2-and-cff-webfonts.md`), the row's headline
remaining item after Phase 1042 closed the CID-keyed slice. Scope: a
CFF2-variable OTTO webfont loads, its charstrings run to their ends, the
blend and vsindex operators apply the default coordinates (every delta zero —
the default master — through the existing Type 2 interpreter), and malformed
CFF2 structures refuse the face. No instancing: no avar, no HVAR, no
user-space coordinates — the default master only. CFF 1 and the CID-keyed
behavior #995 and #1042 landed stay as they are (suite 1042 and
`1042-check-cid-render.py` are the regression gate, and `make test` ran green
on top of the CFF2 engine before the CFF2 suite was added).

## What was wrong

Phase 995's parser refused any CFF table whose major version was not 1, so a
CFF2 face — the variable-outline format every modern variable CFF webfont
ships — failed `load_memory` and the page painted the fallback glyph behind
CSS source hints the engine's own layer admitted. The task row had carried
"CFF 2 outlines are refused with a recorded reason" since 995 landed.

## Contract and implementation

The contract is TN 5177 (the CFF2 specification) as the webfont sanitizer's
CFF2 validator reads it and fontTools 4.69.1's CFF2 reader agrees on it:

- Header: major 2, minor 0, `hdrSize`, and the Top DICT length as a 16-bit
  field — the Top DICT is one DICT, not an INDEX. The Global Subr INDEX sits
  straight after the Top DICT; CFF2 has no Name, String or Charset INDEX.
- The Top DICT whitelist is the sanitizer's: `FontMatrix`, `CharStrings`,
  `FDArray`, `FDSelect`, `vstore`. Any other operator — FontBBox, charset,
  Encoding, Private, the CID keys — refuses the face. CharStrings and FDArray
  are required; FDSelect is optional (absent means every glyph is FD 0, as
  the sanitizer's own map-default does).
- INDEXes are CFF2: the count is a 32-bit field, count 0 is an empty INDEX
  with no offSize and no offsets, offSize is 1–4, and the size arithmetic is
  guarded against the 32-bit count. The CharStrings INDEX count must equal
  maxp's `numGlyphs` and be at least 2.
- FDArray: an INDEX of Font DICTs each carrying nothing but `Private [size,
  offset]` — there is no per-FD FontMatrix override in CFF2 (a Font DICT
  carrying anything else refuses, as the sanitizer's Font DICT whitelist
  does), and a Font DICT without a Private entry refuses even at size 0.
  Each Private DICT keeps the CFF 1 operators minus the four CFF2 refuses
  (`ForceBold`, `initialRandomSeed`, `defaultWidthX`, `nominalWidthX`), with
  `Subrs` Private-relative as before, plus the two CFF2-only operators
  (`vsindex`, `blend`) at DICT level: an FD's Private `vsindex` names the
  ItemVariationData its charstring blends start from, and a DICT-level
  `vsindex` after a `blend` refuses.
- FDSelect formats 0, 3 and 4 — format 4 is CFF2's own: 32-bit range firsts
  with 16-bit FDs, for faces past the 16-bit glyph counts. The ranges are
  contiguous and ascending, the sentinel equals `numGlyphs`, and every FD a
  glyph names must exist in the FDArray.
- The `vstore` operator names an ItemVariationStore that opens with a u16
  byte count (0 = an empty store, which leaves no regions for any blend to
  name). Format 1 only: the region list is bounds-checked and its
  coordinates must be ordered, in F2Dot14 range, and must not straddle the
  default (a peak past zero may not have a start below it); each
  ItemVariationData carries its own region index count, and the store
  fills one region-count entry per item — the table the charstrings'
  `vsindex` indexes.
- The charstring interpreter runs CFF2 through the same code path with three
  dialect rules: no width parsing (the width parity check never fires), no
  `endchar` and no `return` — a CFF2 charstring ends by running out of
  bytes, and the run-to-end probe #1042 built for CID-keyed faces grades
  that natural end while the path a glyph ends on closes there, as `endchar`
  closes the one a CFF 1 glyph ends on — and `vsindex`/`blend` operators:
  `vsindex` may fire once, before the first blend, and must name an item the
  store has; `blend` pops its count, needs `n·(k+1)+1` operands on the stack
  (k = the vsindex item's region count), pops the `n·k` deltas and keeps the
  first n defaults — which at the default coordinates is the identity, so
  the default master is exactly the charstring's non-blended outline. The
  arithmetic, logic, storage and random escape operators CFF2 refuses (and
  with them the CFF 1 legacy `hstem3`/`vstem3`/`div`) refuse; the flex
  family stays. The argument stack caps at 48 for CFF 1 and 513 for CFF2,
  the bounds both sanitizers enforce.
- Deliberate strictness, recorded rather than hidden: FDArray is required
  (real CFF2 faces always carry it; the sanitizer does not demand it
  explicitly), the FDSelect sentinel must equal `numGlyphs` (the sanitizer
  accepts a shorter map and defaults the rest to FD 0), and the region list's
  axis count is not tied to an fvar table (this engine has no fvar reader;
  the fixture corpus carries fvar for browser fidelity, and the store's own
  arithmetic is what the blends consume).

## Fixtures and verification

The fixtures are generated byte by byte and validated by an oracle that is
not the engine — fontTools 4.69.1's CFF2 reader, which parses the header,
Top DICT, FDSelect (including format 4's 16-bit FDs), FDArray, per-FD
Private DICTs and the ItemVariationStore, and draws every glyph back:

```sh
python3 tests/font/1097-make-cff2-fixtures.py   # 16 fixtures + 1097-cff2-oracle.json
python3 tests/font/1097-check-cff2-render.py --binary build/litebird
```

Sixteen fixtures: the curve face as CFF2 (one FD, FDSelect format 0); the
two-FD face (per-FD Private DICTs and Local Subrs, FDSelect format 3, O's and
S's whole outlines in FD 1's subroutines called with the bias-relative
numbers, as the CID face does); the FDSelect format 4 face (32-bit firsts,
16-bit FDs); the blend face (two store items over two regions and one, I's
and S's opening rmovetos blended — S through a charstring vsindex — with
every delta the fixed 16.16 zero); Ahem as CFF2 (278 glyphs); the FontMatrix
face (0.002, twice the default); two CFF2 subsets harvested in the wild from
the webfont sanitizer project's corpus (`1097-world-cff2-a.otf`, the
three-glyph format-4 FDSelect face, and `1097-world-cff2-b.otf`, the
seven-glyph face with real blends, a real vsindex and a real
ItemVariationStore; accepted by Chromium 158; Adobe/Google, Open Font
License); and the fourteen-face refusal corpus. The generator also grades
its own faces against the TrueType twin before the engine exists: the
curve, two-FD, format-4 and blend faces' fontTools bounds and advances equal
the twin's, because the blend deltas are zero at the default coordinates.

The render check paints one page per face through the engine's
`--render-png` and compares exact RGBA pixels: the CFF2 Ahem against the
TrueType Ahem reference (80 px wide, 1,600 black pixels), and the one-FD,
format-4, blend and two-FD faces against the CFF 1 face's page. (The
FontMatrix face's doubling is graded by the unit suite's ink-box arithmetic:
at page level the doubled glyphs overflow the line box and the pages clip
differently, so there is nothing exact to compare.)

The unit suite (`tests/suites/1097-cff2-webfonts.cpp`, one test, in the
suite list by its file) proves, against the same fixtures:

- The one-FD CFF2 face, the CID-keyed 1042 face, the name-keyed 995 face and
  the TrueType twin rasterize byte-identically — width, height, bearings,
  coverage — at 20 px and 40 px, as do the two-FD, format-4 and blend faces:
  whether the outline arrives through a CFF 1 or a CFF2 container, and
  whichever FDSelect format names a glyph, cannot change the answer, and the
  default master of the blend face is the twin's outline to the unit. The
  advances are hmtx's.
- Ahem, CFF2, matches the TrueType Ahem byte for byte across the 95
  printable ASCII codepoints.
- A Top DICT FontMatrix override (0.002, twice the default) doubles the ink
  box: width exactly twice, height within the bitmap rounding of twice,
  bearing twice, ink near four times.
- The world faces rasterize within two pixels of fontTools' independent
  bounds for their mapped glyphs — the format-4 face's A and a, the blend
  face's x and a CJK glyph from its real ItemVariationStore — and their
  advances are hmtx's.
- The refusal corpus refuses the face: the FontBBox the Top DICT does not
  allow, the misshapen format-4 ranges (a sentinel past `numGlyphs`, a first
  range off zero, an FD the FDArray does not have), the ItemVariationStore
  out of the table and in a format nobody knows, the blend with its vstore
  operator removed, the charstring vsindex past the store's items, the blend
  whose stack cannot hold its operands, the `return` and the `abs` CFF2
  refuses, the CharStrings count disagreeing with maxp, the Font DICT
  without a Private entry, and the minor version the format does not have.
- The watch's Chromium 158 trial of the merged face found the one defect the
  first landing missed, in the CSS layer above the parser: a source whose
  `format()` hint is present but empty — `format('')`, `format("")`, a
  whitespace-only argument, bare `format()` — was read as claiming nothing
  and taken, where the browser skips it and falls through to the next source
  (the trial page's graded answer: the TrueType fallback's 48 for `IOS` at
  16px against the engine's 30.4). The parser now records whether a
  `format()` was written at all, and a present-but-empty hint skips the
  source as an unknown keyword does; a source with no `format()` stays the
  sniffing case, a known hint keeps the CFF2 face, a broken source before a
  usable one skips without breaking the list, and a rule with nothing
  filter-readable registers no family. The re-trial added three syntax
  doors the same trial shape caught: a quoted hint that does not read
  exactly as a keyword (`format(' opentype ')` is not `opentype`), a second
  `format(` in one source, and a `tech(` naming a technology outside the
  grammar (`tech(bogus)`) — each spoils the source and falls through to the
  next, also with a broken source ahead of it. Its second pass fixed the
  flip side, with TrueType control faces pinning the parser itself:
  whitespace and comments between the closing quote and the paren are
  syntax and not hint text (`format('truetype' )`, `format('truetype'/**/)`),
  a CSS escape resolves before the match (`format('true\74 ype')` claims
  `truetype`), and the technology names CSS Fonts 4's `tech()` grammar has —
  `variations`, `palettes`, `incremental`, `features-opentype`,
  `features-aat`, `features-graphite`, `color-colrv0`, `color-colrv1`,
  `color-svg`, `color-sbix`, `color-cbdt`, comma lists included — keep the
  source, while a name outside the grammar (`tech(feature-clipping)`) skips
  it, as the trial's 22 TrueType source-selection losses demanded. The
  next screen turned the door around: a quoted string followed by another
  token (`format('true' 'type')`) is a parse error that spoils the source
  — the parser had been reading the second token into the same argument —
  and a backslash-newline inside the quotes is the string's line
  continuation, which produces nothing and keeps it. The trial of the
  merged head turned to the container: the tag of the charstring table
  names the format, so `parse_cff` no longer hands a first byte of 2 to
  `parse_cff2` — a CFF2 body under the `CFF ` tag refuses, as Chromium's
  sanitizer and `main` refuse it, and the `src` list falls through to the
  next source; a CFF2 body lives in the table called `CFF2`, which is the
  only call `load_memory` routes there.

## Files

`src/render/FontRenderer.cpp`, `include/litebird/render/FontRenderer.hpp`,
`tests/font/1097-make-cff2-fixtures.py`, `tests/font/1097-check-cff2-render.py`,
`tests/font/1097-*.otf`, `tests/font/1097-cff2-oracle.json`,
`tests/suites/1097-cff2-webfonts.cpp`, `README.md`,
`docs/tasks/652-woff2-and-cff-webfonts.md`.

## Described in

[finding 1097](../findings/1097-cff2-sources-were-never-loaded.md),
[Phase 995](../phases/995-cff-otto-webfonts.md),
[Phase 1042](../phases/1042-cid-cff-webfonts.md),
`tests/suites/995-cff-otto-webfonts.cpp`,
`tests/suites/1042-cid-cff-webfonts.cpp`,
`tests/suites/1097-cff2-webfonts.cpp`, ROADMAP.md Tier 1 item 1 / Wave 1
Fonts and shaping.
