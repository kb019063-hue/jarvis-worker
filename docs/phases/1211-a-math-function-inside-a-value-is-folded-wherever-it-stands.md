# Phase 1211: A math function inside a value is folded wherever it stands

Row `docs/tasks/847-calc-terms-keep-their-written-order.md`, [finding 1211](../findings/1211-the-math-function-was-folded-only-where-a-length-was-meant.md).

## What was wrong

The row was written in Phase 847 and its own claim — `width: calc(10px + 2em)`
read back as written — was mended by Phase 932, whose `canonicalize_calc_folded`
sorts and folds. Measured first, before believing either: 43 readings on `main`
`9cdd652` agree with Chromium 158, so the row's headline is stale and the phase
says so in the row's file rather than mending it twice.

The gap that remains is the same fold one door in. `canonicalize_calc_folded` is
called by the normalisers that are typed for it, and not by the ones that take a
value apart and put it back together: a grid track list, `translate`, `rotate`,
`border-spacing`, `border-image-width`/`-outset`, the logical sizes. Those hand
their text's math functions back as written, so the same `calc()` is folded on
`width` and not inside `grid-template-columns`.

## What changed

`src/js/DomStyleBindings.cpp`:

1. **`fold_math_functions(property, value)`** — a walk of the value that folds
   every `calc()`/`min()`/`max()`/`clamp()` it holds with
   `canonicalize_calc_folded`, innermost first (the arguments are folded before
   the call that holds them is rebuilt and offered), and keeps the text it had
   wherever the folder refuses. It skips quoted strings, `url()` (a `data:` URL
   is full of parentheses) and every custom property.
2. **`Block::store`** calls it once, so the pass covers every normaliser there
   is and every one added later — the list of normalisers that needed it is
   the reason the gap existed at all.
3. **A declaration that holds an unsubstituted `var()` or `env()` is left
   whole** (CSS Variables 1 §3.1: its text is not parsed until the
   substitution), so a `calc()` beside the token is not folded either.
   Virel's trial page `p1211` (108 lines) found the six lines this costs —
   `margin: calc(10px + 2em) var(--MyVar)`, a `transform` and a `border` of
   the same shape, in inline style and in a stylesheet's CSSOM — and sent the
   pull request back on 19 December; the guard is the fix, and page `ch` is
   those four lines plus one plain track list.

No property lost an answer: the second page's readings (`var()`, a custom
property, a string, a URL, a nested `calc()`, a `min()` list, an already-folded
sum, and the sum both references refuse) go from two wrong on `main` to none.

The row's title is not struck in this pull request: `AGENTS.md` is 80,017 bytes
on `main` without the rows that are still inline — 17 over the 80,000 it may
weigh — so any strike of a row that has a file grows it, and `check_docs.py`
fails a pull request that grows the file while it is over. The row's file says
it is done, and the strike (and the move to `docs/tasks-done.md`) is the landing
session's at the end of the watch.

## What it was measured with

Two pages, Chromium 158 read whole with `tools/watch/chrome.sh`, `main` `9cdd652`
and this head compared with `tools/watch/try.sh`:

| page | lines | wrong on `main` | wrong with it | mended | lost |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `cd`, 52 properties that take a length, an angle, a time or a number | 52 | 19 | 9 | 10 | 0 |
| `ce`, the guards: `var()`, a custom property, a string, a URL, a nested `calc()`, a `min()` list, a folded sum, a refused one | 9 | 2 | 0 | 2 | 0 |
| `ch`, the send-back: a `calc()` beside an unsubstituted `var()` or `env()` in `margin`, `transform`, `border` and `width`, and one plain track list | 5 | 1 | 0 | 1 | 0 |

By case: `cd` main 33 of 52 as the browser has them, with it 43, LOST 0.

The suite is `tests/suites/1211-a-math-function-inside-a-value-is-folded-wherever-it-stands.cpp`
(five doors, the strings transcribed from the two pages); `make test` passes all
1087 engine suites, and the conformance counts are unchanged from `main`: DOM
tree 1973/1973, JS 1154/1158, DOM 678/678, URL 1188/1188, XML 1718/1718, WPT
9570/9824 with the same 254 listed, diff-trees 1500 pages and 0 differ.

## What is still open

Of the nine lines of `cd` that still differ, three are on `main` as they are
here and are not this row's:

1. **`scale: calc(1 + 0.5)`** — `canonicalize_calc_folded` refuses a call whose
   whole value is a number, where Chromium writes `calc(1.5)`. The folder is
   `include/litebird/css/Calc.hpp`'s, and `opacity` and `flex-grow` reach the
   same answer through their own numeric normalisers.
2. **A position or a size with one component** — Chromium fills the second
   (`background-position: 10px` is `10px center`, `background-size: 10px` is
   `10px auto`), this engine answers the one component, on `main` and here
   alike. That is a fill, not a fold.
3. **`z-index` and `order` with a `calc()`** — refused outright on `main`
   `9cdd652` (`calc(1 + 2)` reads `""` where Chromium reads `calc(3)`), which
   is a regression of a later lane than Phase 932's; and `shape-margin` and
   `mask-position`, which are not properties of this engine yet.
