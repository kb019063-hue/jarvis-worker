# Finding 628 — the terminal decided its clusters from half a class table

**Severity:** medium — the geometry was right and the ink landed in the right
cells, but which characters share a cell was decided by a partial reading of
UAX #29, so every sequence the full class table joins was drawn as several
cells where a browser draws one.

**Found by:** reading the terminal renderer's cluster walk against UAX #29 and
counting the classes it could decide: Extend from the width table's
zero-width entries, the joiner, variation selectors, skin-tone modifiers and
regional-indicator parity. The annex has five more classes the walk had never
heard of.

## What was wrong

`extends_cluster` decided what joins a cell from the character data it could
see, and the data it could see was a handful of code points:

- **GB10 had no glue condition.** The rule was "whatever follows a ZWJ joins",
  so a ZWJ before a plain letter was one cell where every engine draws two,
  and the renderer had no way to see that a joiner is only a joiner when it is
  glued to a preceding Extended_Pictographic.
- **GB11 did not exist.** Hangul jamo were drawn one per cell; `갂` — one
  syllable, one cell in every engine — came out as three.
- **GB9 did not exist.** A Prepend character broke the cluster before what
  follows it; U+0600 joined nothing.
- **GB4/GB5/GB6 were half-implemented.** A control character broke the cluster
  because it was replaced with U+FFFD, but a format character that reaches the
  walk — U+2060, say — took the zero-width branch and joined, where the
  standard breaks the cluster on both sides of a Control.
- **The ambiguous width class was not a class.** The width table listed `W`/`F`
  and the zero-width entries, with one column as an unlisted default, so
  East_Asian_Width `A` was no class at all — correct in behavior, invisible in
  the table, and unreachable to anything that asks the table what a character
  is.

The partial table was not wrong about the cases it covered; it was silent
about the rest, and silence is what a renderer draws as separate cells.

## What it took

The classes the walk was missing are the ones the standard defines, so the
answer is the standard's table rather than more character-by-character
special cases: `tools/gen_terminal_grapheme_tables.py` probes Node.js's
`Intl.Segmenter` for every code point, derives the five class sets, and checks
its own UAX #29 implementation against the oracle over 5,314,206 strings
before it writes anything. The renderer's `extends_cluster` becomes a lookup
in that table with the standard's rule order, and the one piece of state the
two-code-point signature cannot carry — whether the last code point is a
joiner glued to a preceding ExtPict — is tracked in the walk.

The width generator gains the ambiguous class as runs at width one, so the
class is in the table; the rule itself was already right, and the cross-check
against Python's Unicode data stays at 0 disagreements over 282,230 code
points.

The conformance check's model is rebuilt from the same generator, so the
verifier and the renderer cannot drift: the six new cases it runs are the six
classes the full table newly decides, and the suite asserts the same through
the renderer's public stream. The measurement that says the table is the
standard's is the generator's own cross-check, not the renderer's output —
a renderer that agreed with a wrong table would pass every case written from
that table.
