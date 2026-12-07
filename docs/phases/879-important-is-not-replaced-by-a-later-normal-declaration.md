# Phase 879 — a later normal declaration does not replace an important one in a block

Task: "`!important` loses to a later normal declaration in one block"
(row struck in this pull request; task file
`docs/tasks/847-important-loses-to-a-later-normal-declaration.md`). Found by the
declaration-list differential of Phase 847. Finding 879; agent Tern.

## 1. What was wrong

Parsing a declaration block replaced an `!important` declaration with a later
normal one of the same property. `style="color: red !important; color: blue"`
kept `color: blue;` as the declared value, `cssText` and `getPropertyValue`.
Chromium 158 and jsdom 31 keep `color: red !important;`.

The computed colour was right for the `style` attribute and for a sheet rule
(red), because the cascade in `src/css/StyleResolver.cpp` already compares
importance first. So the defect was in what the block stored, which the
read-back paths report. The task file's "Files" list named the cascade files;
they are not changed here.

The same storage was reached three ways: the `style` attribute, a `cssText`
write (which then also computed blue, since its block had lost the important
entry), and a sheet rule's own `style.cssText`.

Origin: finding 879. `Block::store` in `src/js/DomStyleBindings.cpp` set
`existing->important = important` for any entry it overwrote, and
`apply_declarations` sent every parsed declaration through it. Both were
written in `5b2657c5` (2026-11-13, "DOM bindings: CSSStyleDeclaration …"),
verified with `git log -S` and `git show 5b2657c5`. The `inline_mode` argument
of `apply_declarations` came later, in `f5ed2391` (Phase 37); it changes which
flag the call passes, not the overwrite.

## 2. The reference answers

Measured in jsdom 31.0.0 (`npm install jsdom@31.0.0`) and, for the attribute and
the `cssText` answers, as recorded by Phase 847 from Chromium 158.0.0:

| Input | `cssText` | computed `color` |
|---|---|---|
| attr `color: red !important; color: blue` | `color: red !important;` | red |
| attr `color: red; color: blue !important` | `color: blue !important;` | blue |
| attr both `!important`, blue last | `color: blue !important;` | blue |
| `cssText = 'color: red !important; color: blue'` | `color: red !important;` | red |
| `setProperty('color','blue')` after `!important` red | `color: blue;` | blue |
| sheet rule `p.g { color: red !important; color: blue }` | `color: red !important;` | red |
| attr `margin: 1px !important; margin: 2px` | `margin: 1px !important;` | `margin-top` 1px |
| attr `margin-top: 1px !important; margin: 2px` | `margin-top: 1px !important; margin-right: 2px; …` | `margin-top` 1px |
| attr `color: red !important; color: var(--c)` | `color: red !important;` | red |

`setProperty` replaces, as CSSOM requires; that row is the one the change must
not touch.

## 3. What changed

- `src/js/DomStyleBindings.cpp`: `set_while_parsing`, a helper for parsing a
  block. A normal declaration does not replace an important entry that the block
  already holds. It keeps the important entry where it was, or puts it back
  where it was when the normal declaration displaced it. Used by
  `apply_declarations` (the `style` attribute and the `cssText` write) and by the
  block a sheet rule is loaded into. `setProperty` is not changed.
- `tests/suites/879-important-is-not-replaced-by-a-later-normal-declaration.cpp`:
  the table above.
- `tests/computed/declaration-ledger.txt`: 26 lines deleted, the answers that now
  agree with both references, and the header count updated. Written by
  `make diff-declarations-write` from a run and read by hand: the only changes are
  deletions and the header.

## 4. What is not covered

- A longhand that is important and a shorthand that is normal, where the
  shorthand covers more than the important longhand: the restore works on the
  entry's own name and on the entries the normal declaration displaced, so it
  holds for `margin-top` against `margin` (the suite's `s2`). A case where a
  normal shorthand covers a longhand that is important under a different
  spelling (for example a logical inset against a physical one) is not measured.
- Stylesheets with two declarations in one rule are covered in the rule block
  (the `g` element and `cssRules[0].style.cssText`). The cascade in the engine
  was already correct there; the block read-back was the defect.

## 5. Verification

- `make -j2 all`: exit 0.
- `make suite SUITE=a_later_normal_declaration_does_not_replace_an_important_one_in_a_block`:
  PASSED.
- `make -j2 test`: exit 0, all 855 engine suites pass (the final run, with the
  suite and the ledger in place).
- `make diff-declarations`: exit 0, "every graded answer agrees, and the ledger
  is exact" (412 disagreements, down from 438; no new ones).
- The same change against the two open pull requests that also change
  `src/js/DomStyleBindings.cpp`: #875 merges cleanly with it. #840 conflicts with
  `origin/main` already, in the `ValueKind` enum and the initial-values table,
  and conflicts with this change in those lines only. Whichever of #840 and this
  pull request merges second merges the other.
- `make diff-computed`: exit 0 (47 disagreements, unchanged, ledger exact).
- `make diff-style-api`: exit 0 (25 disagreements, unchanged, ledger exact).
- `make diff-rules`: exit 0 (908 disagreements, unchanged, ledger exact).
- `python3 tools/ci/check_docs.py` and `python3 tools/ci/check_suites.py`: exit 0.
