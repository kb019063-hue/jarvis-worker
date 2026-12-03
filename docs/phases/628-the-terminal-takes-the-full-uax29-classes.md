# Phase 628 — the terminal's clusters are the full UAX #29

The terminal view places text one cell per grapheme cluster, and until this
phase it decided what a cluster is from a partial reading of UAX #29: combining
marks, variation selectors, the zero-width joiner, skin-tone modifiers and
regional-indicator parity. The annex has more Grapheme_Cluster_Break classes
than that, and a sequence that needs any of them was drawn as separate cells —
a ZWJ emoji sequence that a browser draws as one glyph came out as three or
five, Hangul jamo that form a syllable were split at every class boundary, and a
Prepend character broke a cluster the standard says it never breaks.

The width tables had the same shape of problem in the other direction: they
modelled East_Asian_Width `W`/`F` (two columns) and the zero-width classes,
with one column as an unlisted default. The ambiguous class — Greek, Cyrillic,
Hebrew, Arabic and the rest of the characters a CJK terminal draws narrow — was
no class at all, implicit in "everything else".

## What changed

1. **The Grapheme_Cluster_Break class tables (`tools/gen_terminal_grapheme_tables.py`,
   `include/litebird/render/TerminalGraphemeTables.hpp`,
   `src/render/TerminalGraphemeTables.cpp`)**

   A new generator probes Node.js v22.22.3's `Intl.Segmenter` (ICU 78.2,
   Unicode 17.0) for every code point and derives the classes the renderer
   needs: Extend (GB7, plus the zero-width joiner itself by GB8), what a
   joiner lets follow it (GB8/GB10), the classes that break the cluster after
   themselves (GB4/GB5/GB6), Prepend (GB9) and the three Hangul jamo classes
   (GB11). The generator runs its own UAX #29 implementation over a corpus of
   **5,314,206 strings — every code point in four contexts, a sample of ordered
   pairs, and a curated set of emoji, Indic, Hangul, tag and combining
   sequences — and requires it to agree with the segmenter on every one; the
   last run is 5,314,206/5,314,206**. The emitted file is five compact range
   tables with binary-search accessors, next to `TerminalWidthTables.cpp`.

   The probes settle the classes that a table read off a file would get wrong
   in the corners: a ZWJ joins what follows only when the joiner is itself
   glued to a preceding Extended_Pictographic (man, ZWJ, woman is one
   cluster; the letter a, ZWJ, the letter b is two); `U+2060`-`U+206A` break
   before a ZWJ while
   `U+200B` does not; regional indicators are neither Extend nor ZWJ-follow,
   which is what lets the parity rules keep owning them.

2. **The renderer's cluster walk (`src/render/TerminalRenderer.cpp`)**

   `extends_cluster` is now table-driven and implements the rule order of the
   standard: a Control breaks the cluster after itself and before itself
   (GB4/GB5/GB6), Extend joins what it follows (GB7, and the joiner by GB8),
   a joiner lets an ExtPict follow it only when the joiner is glued to a
   preceding ExtPict (GB10), Hangul jamo join by the L/V/T matrix GB11
   induces, and a Prepend never breaks before what follows (GB9). GB12/GB13
   stay with the caller, which needs the parity of the whole preceding
   regional-indicator run rather than of two code points. The GB10 state —
   whether the last code point is a joiner glued to a preceding ExtPict — is
   tracked in the walk, because the rule needs the character before the joiner
   and the two-code-point signature cannot see it. CR and LF cannot reach the
   function: the sanitizer replaces them with U+FFFD before the walk, so GB3
   has no case.

3. **The East_Asian_Width ambiguous class
   (`tools/gen_terminal_width_tables.py`, `include/litebird/render/TerminalWidthTables.hpp`,
   `src/render/TerminalWidthTables.cpp`)**

   The width generator now collects the ambiguous class and emits it as runs
   at width one, so the class is in the table instead of implicit in the
   default. The rule the table encodes is unchanged and is cross-checked
   against Python's Unicode data on every code point both know:
   **282,230 code points agree, 0 differ**. The table grows from two classes
   to three (713 wide runs, 176 ambiguous runs, 336 zero-width runs).

4. **The conformance check (`tools/conformance/verify_terminal_clipping.py`,
   `tools/conformance/terminal_clipping_fixture.cpp`)**

   The verifier's cluster model is the same full UAX #29, built from the same
   generator (`class_sets`), so the model and the tables share one derivation
   rather than two that can drift. Six cases join the hand-specified grids,
   one per class the full table newly decides: a ZWJ emoji sequence, a ZWJ
   before a plain letter, Hangul jamo, a Prepend, a Control format character,
   and an ambiguous-width character beside a wide one. **The check runs
   40/40**, the 34 it had before plus the six new ones. The fixture and the
   verifier compile the renderer with both generated tables, so a link that
   drops one fails the check.

5. **The unit suite (`tests/suites/628-terminal-grapheme-cluster-classes.cpp`)**

   One suite asserts the same behavior through the renderer's public stream:
   the ZWJ family is one two-column cluster, a letter after a joiner starts a
   new cell, a joiner at the start of the text pulls nothing, L V T joins and
   T L does not, U+0600 joins what follows, U+2060 breaks on both sides and
   takes no column, and an ambiguous character takes one.

The two pre-existing controls stay where they were: the rectangle and image
cases of the clipping check still exercise the geometry path, and the renderer
is still driven through its display list, not through a browser screenshot — a
terminal approximates geometry in cells, and a screenshot would decide the
thing this phase is about with the wrong oracle.
