# Finding 1787 — the float bands of a block stop at the block

A float is placed in the block formatting context it is in (CSS 2.1 §9.5). The engine placed
it in the block that writes it and kept its band there, so a block after that block, whose
lines the float reaches, was not shortened by it. The effect showed only when the float reaches
below its block, because otherwise the following sibling starts below the float anyway.

Measured by Chromium 158.0.8127.0 and the engine at `2ad04f9`: `word` at x 60 in the
engine's 0, in the simplest page; 110 against 0 when the float is two blocks down.

The fix (Phase 1787) moves a block child's escaping bands into its parent's coordinates after
the child is placed. See `docs/phases/1787-a-float-that-overflows-its-block-bands-the-following-sibling.md`.
