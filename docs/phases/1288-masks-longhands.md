# Phase 1288 — The rest of `mask`'s longhands

- **Finding:** [1288 — A shorthand's text is not its store](../findings/1288-a-shorthands-text-is-not-its-store.md)
- **Task:** [The rest of `mask`'s longhands](../tasks/1100-the-rest-of-masks-longhands.md)
- **Suite:** `tests/suites/1288-the-rest-of-masks-longhands.cpp`
- **Pull request:** `#1288`
- **Date:** 2026-12-20

## What the row asked

Phase 1100 made `mask` an inline shorthand over the two of its eight longhands
that were properties here, `mask-image` and `mask-repeat`. The other six —
`mask-position`, `mask-size`, `mask-origin`, `mask-clip`, `mask-composite`,
`mask-mode` — were expandos: the grammar took a layer's position, size, boxes,
operator and mode and dropped them, so `mask: luminance url(a.png)` read
`url("a.png")` here and `url("a.png") luminance` in Chromium 158, and
`mask: url(a.png) center / contain no-repeat` read
`url("a.png") no-repeat` against `url("a.png") center center / contain
no-repeat`. `tests/computed/1100-mask-override` differed on 1,087 of its
11,617 lines, 406 of them the declared and computed `mask` text and 441
`cssText`.

## What changed

The six are properties of `src/js/DomStyleBindings.cpp` now:

- their grammars are the browser's — `mask-position` a `<position>` stored as
  two words (`center` is `center center`, `0` is `0px center`), a bare number
  written as a length; `mask-size` an `<bg-size>` that gains its trailing
  `auto`; `mask-origin` `content-box | padding-box | border-box | fill-box |
  stroke-box | view-box` (`margin-box` is in the spec text the engine copied
  and is refused by Chromium 158 and here); `mask-clip` the same with
  `no-clip`; `mask-composite` `add | subtract | intersect | exclude`;
  `mask-mode` `match-source | alpha | luminance`;
- `mask` writes all eight, and a layer that names none of a component leaves
  it out — the shorthand's reset is the longhand entry, as for `background`;
- a layer's text is composed back out of the eight, in Chromium's order
  (`image position / size repeat origin clip composite mode`), dropping the
  initial ones, and a size always writes the position in front of it, even
  the initial `0% 0%` (`mask: url("a.png") 0% 0% / cover`);
- the computed values are the browser's: a position computes its keywords
  (`center` is `50% 50%`) and its four-part forms
  (`right 10px bottom 20px` is `calc(100% - 10px) calc(100% - 20px)`), a size
  folds `auto auto` to `auto`, and every list is cut or repeated to the number
  of computed images — `mask-origin: content-box, padding-box` on one image
  computes `content-box`, a one-word `mask-mode: alpha` beside two images
  computes `alpha, alpha`;
- the computed `mask` joins the eight lists with `" / "`, as Chromium's does;
- `-webkit-mask-position`, `-webkit-mask-size`, `-webkit-mask-origin` and
  `-webkit-mask-clip` are the other names of four of them.

**`mask-border-*` is not here**, and cannot be: Chromium 158 has no
`mask-border-*` property at all (neither `mask-border-source` nor its seven
neighbours, measured), so there is nothing for `mask` to reset in the browser
this engine is measured against. What the task asked for — a page that writes
`mask` after `mask-border` keeps what it wrote — is what both engines do.

## The attribute, which is a store here

The one place this engine cannot be the browser is the one it never was: its
declaration block is text, and a shorthand's text is lossy. `mask: none, none`
beside `mask-image: none` is `mask: none, none` in Chromium's `cssText` and
one image in its store; read back from that text it is two. The style
attribute keeps the shorthand *and*, after it, the longhand whose value the
text does not give back (`mask: none, none; mask-image: none;`), so a read of
the attribute — which is how a computed style is made — finds the store the
style object holds. `cssText` is the shorthand alone, as Chromium's is, and a
rule's text is untouched.

That also made one older habit wrong: `setProperty` compared the text to
decide whether to write the attribute, and this is a change that keeps the
text and changes the store. It compares the entries too now.

## Measurements

`tools/watch/try.sh tests/computed/1100-mask-override` — 11,617 lines, the
browser's answer from `tools/watch/chrome.sh`:

| | lines differing from Chromium 158 |
| --- | --- |
| `main` before this phase | 1,087 |
| this phase | 86 |

1,001 lines mended, **0 lost**. The 1,111 lines the task recorded as owed
(441 `cssText`, 406 declared and computed `mask`, 216 declared `mask-image`,
24 gradient colours and the rest) are down to 86, which are the two shapes
below.

Of what is left, the larger half is a shorthand whose text and store part
company in the other direction: `mask: url(a.png) center / cover no-repeat`
beside `mask-image: none, none` computes `50% 50% / cover no-repeat,
no-repeat` here and `50% 50% / cover no-repeat` there, because the browser's
computed `mask` lists an image for a layer it holds none for. The rest is
`mask: initial` beside a `mask-image` longhand: Chromium writes the eight
longhands as `initial`, this engine writes each one's initial value, and the
`mask` it composes is the same.

The six mask pages of Phases 1005 and 1100 still differ on no line that
`main` had right: `1005-mask-repeat` 3 (gradients, as on `main`),
`1005-mask-isolation` 7 (as on `main`), and `1005-mask-shorthand`,
`1005-mask-cascade`, `1005-mask-matrix` and `1005-shared-mask-repeat` 0.

## What moved in the suites

Four suites of earlier phases stated the old model and are updated to the
browser's answers: `1100-mask-shorthand` (a layer that names no image declares
`initial`, a position-only layer keeps its position, `cssText` is the
shorthand alone, eight longhands listed), `1134-webkit-mask-is-the-other-name-
of-mask` (eight longhands, the seven that stand when one is removed, and a
computed gradient's colours), `1200-a-copy-made-from-the-attribute-reads-mask`
(the attribute keeps the longhand it must, `cssText` and a rule's text do
not), and `244-a-function-is-a-grammar-too` (a layer keeps its position, size
and mode, and `mask: border-box` still reads `none`). No other suite changed,
and `./build/test_suite` passes whole.
