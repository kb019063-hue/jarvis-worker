# Finding 889 — CJK ambiguous mode was not modelled

**Severity:** a real wrong answer under a real terminal setting: with the
terminal in the CJK ambiguous mode, every East_Asian_Width `A` character was
drawn one column too narrow, so rows ran short, right-aligned text sat one
column left of where the terminal put it, and whole-cluster clipping dropped
characters that would have fit.

**Found by:** Phase 241's own write-up, which left the question on the record
on purpose — "The CJK ambiguous mode that makes them two is a terminal
setting, not a page property, and this renderer does not model terminal
settings" (`docs/phases/241-a-terminal-cell-is-a-character.md`, "What is
deliberately left"). The first sentence of that paragraph (one column, the
default) was right; the last clause was the defect: the process draws to a
terminal whose setting it can be told, the way it is told the clock and the CA
file, so "does not model" meant "answers wrong when asked".

**What changed:** `terminal_width_of` takes `ambiguous_wide` (default
`false`); a listed run of width one — the ambiguous class — answers two when
the flag is set, and the wide runs, the zero runs and unlisted code points
answer the same either way. `TerminalRenderer` reads
`LITEBIRD_TERMINAL_AMBIGUOUS=wide` at each construction (the fifth
constructor parameter's default), keeps the bit, and passes it to
`cluster_width` where the grid is written. The verifier's fixture gains
`unicode_ambiguous_wide`, the same `±日` row under the setting, and the
runner strips the variable for every other case so the forty that were green
stay hermetic (Phase 889).

**What this does not fix:**

- One column remains the default when the environment says nothing, and
  `"wide"` is the only word that turns the mode on — the setting is read
  once per construction, not watched, so a renderer built before the
  terminal's mode changed keeps the mode it was built with.
- The mode widens the ambiguous class as a class; individual characters a
  terminal might treat differently inside it (some terminals give U+00AD
  differently, say) are not special-cased.
- The shell passes the setting through the environment only — there is no
  command-line flag and no per-page override, deliberately: the setting
  belongs to the terminal, not the page (Phase 241's first sentence stands).
