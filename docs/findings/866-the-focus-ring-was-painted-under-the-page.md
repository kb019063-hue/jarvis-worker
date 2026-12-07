# Finding 866 — the focus ring was painted under the page

**Severity:** cosmetic, but it hid the shell's one focus indicator exactly
where it mattered: on the focused element itself, whose own ink overwrote the
ring's marks.

**Found by:** the terminal row's open clause, recorded when the ring was
added: "focus-ring marks being painted before later content can overwrite
them."

**What changed:** the terminal renderer's halves are split (`execute` then
`to_ansi_string()`), and the shell paints the ring between them — content
first, ring on top, one serialization (Phase 866).

**What this does not fix:**

- The GUI path was already correct and is untouched; only the terminal frame
  had the order backwards.
- The ring is still one cell thick, still cell-aligned, and still drawn only
  around the shell's chosen interactive element — the recording of focus
  itself is the shell's, not the engine's.
