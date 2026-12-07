# Terminal viewport clipping and ink

**Terminal viewport clipping and ink** (Phase 183, finding 187): borders, shadows and text honor rectangular clips; borders, focus outlines and shadows no longer clamp wholly offscreen geometry onto the viewport, and per-side colors and alpha are retained. `tools/conformance/verify_terminal_clipping.py` decodes the public ANSI output and checks 26 hand-specified grids (2/26 before, 26/26 after), including an empty viewport that used to crash.

**Phase 203** (`docs/phases/203-page-text-cannot-command-the-terminal.md`, finding 207) ensures page-text cell output cannot emit control bytes; **Phase 241** (`docs/phases/241-a-terminal-cell-is-a-character.md`, finding 245) made that rule a character rule rather than a byte rule: a cell holds a UTF-8 grapheme cluster and its column width, a combining mark or zero-width joiner joins the cell before it (UAX #29), a wide character (UAX #11 W/F, from `tools/gen_terminal_width_tables.py`) takes two columns and its second column is not written because the terminal advances over it, and C0/DEL/C1/U+2028/U+2029 plus malformed UTF-8 become U+FFFD one per undecodable byte instead of `?` one per byte. The conformance file now checks 31 hand-specified grids (26/31 before, 31/31 after), and an 80-column render is exactly 80 columns per row by Python's independent East_Asian_Width count.

**Phase 598** ([phase](docs/phases/598-terminal-flags-are-regional-indicator-pairs.md), [finding](docs/findings/598-the-flag-was-two-narrow-letters.md)) implements the adjacent regional-indicator clause: GB12/GB13 pair RI runs by parity (`RI RI / RI RI`), a completed flag takes two columns although either indicator is narrow, and placement asks the completed cluster for width rather than the last extension examined. The three new independently decoded ANSI grids fail on the old renderer while its 31 existing grids stay green; the verifier is now **34/34**, and the standalone suite checks parity plus whole-cluster clipping at both viewport edges.

**Phase 212** (`docs/phases/212-shell-frame-text-cannot-command-the-terminal.md`, finding 216) sanitizes URL, focused tag/ID and status text at the shell ANSI frame boundary, keeping stored navigation and DOM data intact.

**Phase 248** ([finding 252](docs/findings/252-worker-error-terminal-control.md)) sanitizes the default unhandled worker-error diagnostic, while preserving the ErrorEvent message; the real CLI verifier passes 3/3, up from 2/3.

**Phase 269** ([finding 283](docs/findings/283-js-error-terminal-control.md)) sanitizes uncaught JS and unhandled rejection diagnostics without changing thrown values or events; the CLI verifier passes 6/6, up from 2/6.

**Phase 368** ([finding 368](docs/findings/368-page-text-could-command-the-terminal.md)) found the dumps were the one path left: `--dump-dom` printed a page's title, attributes, text nodes and comments exactly as written, so `<title>OK&#27;]0;OWNED&#7;` retitled the window and `&#27;]52;` rewrote the clipboard. `terminal_safe` (`src/common/TerminalText.cpp`) replaces every byte a terminal acts on — `ESC`, `BEL`, `CR`, the other C0, `DEL`, and the 8-bit CSI/OSC/DCS — with U+FFFD and keeps a tab, a newline and every byte of well-formed UTF-8, so an ordinary page's dump is byte for byte unchanged; it is applied to `--dump-dom` only, **not** to `--dump-dom-webplatform`, which is the html5lib corpus's data format — filtering that broke `plain-text-unsafe.dat` case #0, whose expected tree keeps a carriage return as two lines, and `make conformance` went 1973/1973 → 1972/1973; `make verify-page-text-terminal-safety` runs the real CLI over a page with an instruction in each of the four fields and passes 21/21, 17/21 with the dumps as they were, and pins the split (the corpus dump keeps its `\r`, the human one does not).**Phase 365** ([finding 365](docs/findings/365-cli-error-terminal-control.md)) sanitizes CLI file-open and navigation-error diagnostics, including a hostile HTTP response; the real-CLI verifier passes 8/8, up from 2/8, without changing paths or loader responses.

**Phase 379** ([finding 379](docs/findings/379-css-paint-terminal-control.md)) filters CSS declaration names and values and paint text, and hardens `terminal_safe` against UTF-8 C1 controls and malformed sequences; its verifier passes 13/13, up from 6/13.

**Phase 387** ([finding 387](docs/findings/387-console-terminal-control.md)) filters page-controlled console arguments and count labels in the interpreter and the independent VM while preserving script values, counter keys and program-owned ANSI decoration; the real CLI verifier passes 7/7, up from 2/7. Redirected console streams are filtered too.

**Phase 402** ([finding 402](docs/findings/402-bytecode-terminal-control.md)) filters bytecode disassembly names and constants and both CLI compiler diagnostics without changing the compiled values; its real-CLI verifier passes 10/10, up from 3/10.

**Phase 424** ([finding 424](docs/findings/424-cli-echo-terminal-control.md)) filters REPL results and CLI echoes of program name, render output paths and GUI initial page while keeping the values, actual paths, navigation and own ANSI unchanged; the real-process verifier passes 16/16, up from 7/16.

**Phase 439** ([finding 439](docs/findings/439-layout-terminal-control.md)) filters element IDs and both text branches in human layout dumps without changing DOM or layout data; its real-CLI verifier passes 9/9, up from 6/9.

**Phase 529** ([finding 529](docs/findings/529-xml-diagnostic-terminal-control.md)) filters document-controlled XML encoding-declaration text in both `--xml-canonical` and `--xml-events` CLI diagnostics via `terminal_safe`, without changing `XmlError`, parser behavior or canonical/event output; `make verify-xml-diagnostic-terminal-safety` captures the real CLI and passes 4/4 checks.

**Phase 628** ([`docs/phases/628-the-terminal-takes-the-full-uax29-classes.md`](docs/phases/628-the-terminal-takes-the-full-uax29-classes.md)) took the full UAX #29 class table, so the old clause "sequences needing the full UAX #29 class table are drawn as separate cells" is closed and was only ever left here stale.

**Phase 866** ([`docs/phases/866-the-focus-ring-survives-the-content-it-rings.md`](docs/phases/866-the-focus-ring-survives-the-content-it-rings.md), [finding 866](docs/findings/866-the-focus-ring-was-painted-under-the-page.md)) closes the focus-ring clause: the renderer's halves are split (`execute` then `to_ansi_string()`), and the shell's terminal frame now paints the ring *after* the page's commands, where the old order let the focused element's own ink overwrite the ring's marks — a text cell took its glyph back in the text's own colour, and the ring showed only where the element had no ink. The GUI path drew its overlay after content already; `tests/suites/866-the-focus-ring-survives-the-content-it-rings.cpp` holds both orders, and `verify_terminal_clipping.py` stays 40/40.

**Still open:** ambiguous-width characters take one column (CJK ambiguous mode not modelled); the filter assumes a UTF-8 terminal, and tabs and newlines are retained, so log-line spoofing is not prevented; other direct terminal writes and terminal input/prompt echo; cell-origin rather than pixel clipping, rounded corners, and shadow blur.

## Files

`src/render/TerminalRenderer.cpp`, `include/litebird/render/TerminalRenderer.hpp`, `src/render/TerminalWidthTables.cpp`, `tools/gen_terminal_width_tables.py`, `tools/conformance/verify_terminal_clipping.py`, `tools/conformance/terminal_clipping_fixture.cpp`, `tests/suites/598-terminal-flags-are-regional-indicator-pairs.cpp`, `tests/suites/866-the-focus-ring-survives-the-content-it-rings.cpp`, `src/shell/BrowserShell.cpp`

## Described in

`docs/phases/183-terminal-ink-stays-in-the-viewport.md`, `docs/findings/187-terminal-ink-crossed-the-clip.md`, `docs/phases/368-the-pages-text-is-not-an-instruction.md`, `docs/findings/368-page-text-could-command-the-terminal.md`, `docs/phases/598-terminal-flags-are-regional-indicator-pairs.md`, `docs/findings/598-the-flag-was-two-narrow-letters.md`; Phase 628: [`docs/phases/628-the-terminal-takes-the-full-uax29-classes.md`](docs/phases/628-the-terminal-takes-the-full-uax29-classes.md); Phase 866: [`docs/phases/866-the-focus-ring-survives-the-content-it-rings.md`](docs/phases/866-the-focus-ring-survives-the-content-it-rings.md), [finding 866](docs/findings/866-the-focus-ring-was-painted-under-the-page.md)

## Note

Terminal cell checks are not a browser screenshot oracle; retain the two pre-existing rectangle/image controls and exercise the real HTML/display-list path
