# Phase 866 — the terminal's focus ring survives the content it rings

**Finding:** [`docs/findings/866-the-focus-ring-was-painted-under-the-page.md`](../findings/866-the-focus-ring-was-painted-under-the-page.md)

The shell's terminal frame painted the focus ring into the cell grid and
*then* ran the page's display list, so the ring's marks — the amber
foreground and the bold on every ringed cell — were overwritten by whatever
the focused element itself painted there. A text cell took its glyph back in
the text's own colour and weight (a background-only command buried only the
background half), and the ring showed only where the element had no ink.
The bitmap/GUI path was already right: it draws its focus overlay after the
content (`renderer.render(overlay)` on a separate list). Only the terminal
frame had the order backwards.

## What changed

- `include/litebird/render/TerminalRenderer.hpp`, `src/render/TerminalRenderer.cpp`:
  the renderer's two halves are split. `execute(display_list)` runs the
  commands into the grid (resetting the opacity walk first, exactly as the
  combined call did); `to_ansi_string()` serializes the grid as it stands.
  `to_ansi_string(display_list)` and `render(display_list, os)` keep their
  behaviour and go through the same halves, so every existing caller and the
  clipping fixture are untouched.
- `src/shell/BrowserShell.cpp`: the terminal frame now executes the page's
  commands, paints the focus ring on top, then serializes once — the same
  order the GUI path already used.
- The focus ring itself is unchanged: a ringed cell keeps what the page drew
  there (glyph and background) and gains the amber bold foreground.

## The suite

`tests/suites/866-the-focus-ring-survives-the-content-it-rings.cpp` reads the
frame back cell by cell: a ringed band cell carries the band's red in the
background with the amber bold foreground over it; the word the element
paints keeps its glyphs *and* takes the marks, where before it took its own
colour back; a ringed cell off the band takes the marks over the bare page.
The control reproduces the recorded failure by order — ring first, content
after — and shows the text cell with no ring mark on it, which is the witness
that the split halves changed something real.

## Checks

```
make test    849 suites (848 on main, and this one new)
```

`python3 tools/conformance/verify_terminal_clipping.py` 40/40 — the fixture's
ring grids draw the ring on an empty command list, so they pass unchanged.
