# Phase 889 — the terminal takes the CJK ambiguous mode

**Finding:** [`docs/findings/889-cjk-ambiguous-mode-was-not-modelled.md`](../findings/889-cjk-ambiguous-mode-was-not-modelled.md)

Phase 241 built the width table and then wrote down, in "What is deliberately
left", that "Ambiguous-width characters (East_Asian_Width `A`) take one
column, the default most terminals use. The CJK ambiguous mode that makes them
two is a terminal setting, not a page property, and this renderer does not
model terminal settings." The first sentence is the default and stays the
default. The last clause is what this phase overturns: the setting belongs to
the terminal the process is drawing to, and the process can be told which
terminal that is — the same way it is told the clock and the CA file — so the
renderer models it as a property of itself rather than pretending the question
is not asked.

The mode is one bit. `terminal_width_of` takes an `ambiguous_wide` argument
(default `false`, so every existing caller answers as before): a listed run of
width one is the ambiguous class, and in the mode it returns two like the wide
class. The wide runs, the zero runs and what is not listed answer the same
either way — only the ambiguous class moves, which is exactly what the mode
means. `TerminalRenderer` gets a fifth constructor parameter that defaults to
`ambiguous_wide_from_env()`, read fresh at every construction from
`LITEBIRD_TERMINAL_AMBIGUOUS` (`"wide"` is the mode; anything else, or
nothing, is the default one-column mode), and passes its member to
`cluster_width` where the grid is written. The free function lives before the
class because default arguments are not complete-class context.
`BrowserShell.cpp` is untouched: its four-argument construction picks the
setting up from the environment like everyone else.

## What changed

- `tools/gen_terminal_width_tables.py`, `src/render/TerminalWidthTables.cpp`,
  `include/litebird/render/TerminalWidthTables.hpp`: the generator emits
  `terminal_width_of(uint32_t cp, bool ambiguous_wide = false)`; the binary
  search is unchanged and the found-run branch returns 2 for a width-one run
  when the flag is set. The table data itself did not move (the regenerated
  files differ only in the function and its comments; the cross-check still
  reports 282,230 code points agreeing with Python 14.0.0, 0 differing).
- `include/litebird/render/TerminalRenderer.hpp`,
  `src/render/TerminalRenderer.cpp`: `ambiguous_wide_from_env()` (before the
  class), the fifth constructor parameter defaulting to it, the member, and
  `cluster_width(cluster, ambiguous_wide = false)` forwarding to
  `terminal_width_of` — the default keeps every existing caller (suites 598
  and 628 among them) answering narrow.
- `tools/conformance/terminal_clipping_fixture.cpp`: one new case,
  `unicode_ambiguous_wide` — the same `±日` display list as
  `unicode_ambiguous`, a four-column viewport, and no flag of its own: the
  mode comes from the environment the runner sets around it.
- `tools/conformance/verify_terminal_clipping.py`: `terminal_columns` takes
  the mode (East_Asian_Width `A` answers two when it is on; the category
  shortcut for marks and the W/F rule are unchanged, and no `Cf` code point
  has EAW W/F, so narrow answers are byte-identical to before for every code
  point); `decode` threads it; the runner strips
  `LITEBIRD_TERMINAL_AMBIGUOUS` for every case and sets `wide` only for
  `unicode_ambiguous_wide`, so the new grid is hermetic and ambient settings
  cannot widen the other forty.

## The suite

`tests/suites/889-the-terminal-takes-the-cjk-ambiguous-mode.cpp` holds the
rule at both levels. `cluster_width` narrow: ± and Ω are one column, 日 two;
wide: ± and Ω two, 日 still two, U+2060 and a mark still zero, a
regional-indicator pair still two — only the ambiguous class moves. The
environment is read per construction and the suite saves and restores it
(suites 242/492's pattern) while asserting `wide` is the mode and `1` is not.
Rendering: `±日` in four columns is `±日 ` narrow (a blank at the end) and
exactly `±日` wide; `A±` in two columns is `A±` narrow and `A ` wide — the
whole-cluster clip of Phase 241 now asks the mode, and a two-column ± that
does not fit in the last column is still dropped whole.

## Checks

```
python3 tools/conformance/verify_terminal_clipping.py    41/41
python3 tools/conformance/verify_terminal_clipping.py \
    --source /tmp/baseline/T.cpp --include-dir /tmp/baseline/include
                                                        40/41 (only unicode_ambiguous_wide fails)
make test    867 suites (866 on main, and this one new)
python3 tools/ci/check_suites.py    477 files of their own
```

The baseline is `origin/main`'s renderer at this branch's merge base: the
fixture's new case compiles against it (four-argument construction) and fails
only there, because it ignores the environment and draws `±` narrow where the
expected grid has the continuation cell a two-column ± earns. Against the
current renderer all forty-one grids pass.
