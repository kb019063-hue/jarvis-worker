# Finding 1097 — CFF2 sources were never loaded

## What was wrong

Phase 995's CFF parser read one major version: any CFF table whose first byte
was not 1 was refused, and CFF2 — the variable-outline format the web's
variable CFF fonts actually ship — was refused with the rest. The cost fell
on variable CFF webfonts: a face that carries `blend` operators and an
ItemVariationStore failed `load_memory` whole, and the page painted the
fallback glyph behind CSS source hints the engine's own layer admitted. The
task row (`docs/tasks/652-woff2-and-cff-webfonts.md`) had carried "CFF 2
outlines are refused with a recorded reason" since 995 landed; #1042 closed
the CID-keyed slice around it and left this row the headline item.

## What changed

Phase 1097 replaces the blanket refusal with a parse of the CFF2 structures
the specification requires: the 5-byte header with the Top DICT length as a
16-bit field, one whitelisted Top DICT (`FontMatrix`, `CharStrings`,
`FDArray`, `FDSelect`, `vstore` — anything else refuses, as the sanitizer's
operator whitelist does), the Global Subr INDEX straight after the Top DICT
with no Name/String/Charset INDEXes, 32-bit INDEX counts, FDSelect formats
0/3/4 with 16-bit FDs, per-FD Private DICTs without width operators, and an
ItemVariationStore whose per-item region counts give the charstrings' blend
operators their arity. The interpreter runs CFF2 through the same code path
as CFF 1 with the CFF2 dialect: no width parsing, no `endchar` and no
`return` — a charstring ends by running out of bytes, the run-to-end probe
grades that natural end and the open path closes there — and `vsindex`/
`blend`, where `blend` pops the `n·k` deltas and keeps the first n defaults,
which at the default coordinates is the identity: the default master is
exactly the non-blended outline. Every glyph's charstring is run to its end
at load, and the refused operators (return, endchar, the arithmetic, logic,
storage and random escapes) refuse the face whole, as the browser's sanitizer
does. No instancing: no avar, no HVAR, no user-space coordinates — the
default master only. CFF 1 and the CID-keyed behavior keep their landed
contracts (suite 1042 and its render check are the regression gate).

## Verification

Byte-assembled fixtures validated by fontTools 4.69.1's CFF2 reader (an
oracle that is not the engine), a browser-level pixel check and a unit
suite:

```sh
python3 tests/font/1097-make-cff2-fixtures.py          # 16 fixtures + oracle
python3 tests/font/1097-check-cff2-render.py --binary build/litebird
# CFF2 Ahem == TrueType Ahem page; one-FD/format-4/blend/two-FD == CFF 1 page
make suite SUITE=tests/suites/1097-cff2-webfonts.cpp
```

The suite grades the CFF2 faces byte-identical to the CID-keyed, name-keyed
and TrueType rasters of the same outlines at the graded sizes — including
the blend face, whose default master is the twin's outline to the unit —
Ahem CFF2 byte-identical to the TrueType Ahem across printable ASCII, the
Top DICT FontMatrix doubling by its arithmetic, two world faces from the
webfont sanitizer's corpus within two pixels of fontTools' bounds, and a
fourteen-file refusal corpus against refusal. The generator's own oracle
grade pins the built faces' fontTools bounds and advances to the TrueType
twin's before the engine runs at all.

## Where the wide contract bit

Two generator bugs taught the contract before the engine ran: the fixture
store's regions first straddled the default (start −1.0, peak +1.0), which
the sanitizer's coordinate rules refuse — a region runs up to the default
without crossing it — and the blend count operand was read as the value
count, where a blended rmoveto blends two values and names them two. Both
were caught by the byte-level oracle before any engine code ran, and the
engine's own blend arity check (`n·(k+1)+1` operands, k from the store item
the vsindex names) is what the refusal fixtures poke.

The watch's Chromium 158 trial of the merged face found one more, in the CSS
layer above the parser: a source whose `format()` hint is present but empty —
`format('')`, `format("")`, a whitespace-only argument, bare `format()` —
was read as claiming nothing and taken, where the browser skips it and falls
through to the next source in the list (the trial page: the CFF2 face first
with an empty hint and the TrueType Ahem second answered the Ahem's 48 for
`IOS` at 16px; the engine took the CFF2 face's 30.4). The parser now records
whether a `format()` was written at all, and a present-but-empty hint skips
the source exactly as an unknown keyword does, while a source that names no
`format()` stays the sniffing case the 652 suite pins. The suite grades the
five forms against the Ahem fallback, the sniffing and known-hint cases
against the CFF2 face, a broken first source skipping without breaking the
list, and a rule with nothing filter-readable registering no family.

The re-trial of the mended head found the next three, all in the same
source-validation grammar: a quoted hint must read *exactly* as a keyword —
`format(' opentype ')` keeps its spaces and is no browser's `opentype` — a
second `format(` in one source spoils it (`format('opentype')
format('woff2')`), and a `tech(` naming a technology outside the grammar
(`tech(bogus)`) spoils it too; the engine took the CFF2 face each time where
the browser fell through to the TrueType fallback (48 against 30.4, again
first and after a broken source). The parser now keeps the raw quoted text
and the `tech(` list beside the trimmed hint, and the filter refuses an
inexact quoted hint, a repeated `format(` and an unknown technology whole.
`format('opentype')` — the exact keyword, quoted — stays valid, as does the
unquoted spelling, which the CSS tokenizer already normalizes.

The second re-trial drove the same parser against two plain TrueType faces
(main's own, so nothing CFF2-specific could hide) and found its flip side:
separators *outside* the quotes are syntax — whitespace, tabs, newlines and
`/*comments*/` between the closing quote and the paren were being appended
to the hint text and failing the exact match (`format('truetype' )`,
`format('truetype'/**/)`), five tech forms named technologies the grammar
has (`tech(variations)`, `tech(features-opentype)`,
`tech(variations, palettes)`, a `tech(` beside a `format(`), and
`format('true\74 ype')` was matched before the CSS escape resolved — 22
readings where the browser and main kept the first source and the head fell
through to the second, both orders of each. The function reader now skips
whitespace and comments to the closing paren after a quoted argument,
resolves CSS escapes (1–6 hex digits, one terminating space), and gates
`tech()` against CSS Fonts 4's `<font-tech>` grammar — `variations`,
`palettes`, `incremental`, the `features-*` and `color-*` names, comma
lists included — refusing names outside it (`tech(feature-clipping)`), so
every graded form answers with the source the browser keeps.

The third trial widened the screen to 57 syntax neighbours and found the
parse-error door pointed the other way: a quoted string followed by another
token — `format('true' 'type')`, with or without a comment between — is one
token too many, and the parser had been reading the second token into the
same argument, spelling `truetype` and keeping a source both Chromium and
main refuse. The function reader now marks whatever follows the closing
string but separators as a parse error (an argument that never closes is
the same), a backslash-newline inside the quotes is the string's line
continuation and produces nothing, and a quoted name in `tech()` — the
grammar's values are identifiers — is an error too; the source skips whole.

The container got its own door: the table's tag names the format. A CFF2
body placed in a table called `CFF ` was being read as a face —
`parse_cff` handed a first byte of 2 straight to `parse_cff2` — where
Chromium's sanitizer and `main` refuse it (a `CFF ` table is CFF 1, first
byte 1, and nothing else) and the `src` list falls through. The
hand-off is gone: `parse_cff` refuses a first byte that is not 1, and
`load_memory`'s `CFF2`-table call is the only road to `parse_cff2`. The
suite retags the curve face's table directory in place and grades the
fallthrough against the TrueType source.
