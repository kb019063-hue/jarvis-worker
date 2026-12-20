# Finding 1288 — A shorthand's text is not its store

- **Phase:** [1288 — The rest of `mask`'s longhands](../phases/1288-the-rest-of-masks-longhands.md)
- **Task:** [The rest of `mask`'s longhands](../tasks/1100-the-rest-of-masks-longhands.md)
- **Suite:** `tests/suites/1288-the-rest-of-masks-longhands.cpp`
- **Date:** 2026-12-20

## Root cause

Two faults, and only the first is the one the row named.

The row's: six of `mask`'s eight longhands were not properties. The grammar
took a layer's position, size, boxes, operator and mode and dropped them, so
the shorthand could not write what it parsed, a page could not read or write
them, and a layer's text came back short of everything but its image and
repeat. Making them properties — each with its own grammar, initial and
computed value, written by the shorthand and composed back out of it — takes
`tests/computed/1100-mask-override` from 1,087 lines differing to 134.

The second is why the last 48 of those would not move. This engine's
declaration block is *text*: the style object writes the attribute and the
computed style reads the attribute back. The browser keeps a declaration
block and never re-reads its own serialization, so a shorthand's text is only
ever an answer, never a source. `mask: none, none` beside `mask-image: none`
writes `mask: none, none` — Chromium's `cssText` and its rule text — and the
store behind it holds one image, where the text read again holds two. Two
corpus cases with the same text and the same store have to answer the same,
and two with the same text and different stores have to answer differently;
no rule of the text can do both.

## What the fix is

The attribute is written with the shorthand *and* the longhands the composed
text does not give back:

```
mask: none, none; mask-image: none;
```

`cssText` stays the shorthand alone, as Chromium's is; a rule's text is
untouched (a rule's declarations live in the rule). A copy made from the
attribute, a reload, a computed style — every reader that goes through the
text — finds the store the style object holds.

That exposed a third, smaller fault: `setProperty` decided whether to write
the attribute by comparing the text it composes before and after, and this is
a change that keeps the text and changes the store (`mask: none, none` over
two layers is still `mask: none, none`). It compares the entries too now.

## The rule this leaves

A model that stores declarations as text is not the browser's model, and the
difference shows exactly where the browser's `cssText` is lossy. The
attribute is not `cssText`: it is the store, and it may say more than the
serialization a page is shown. Where the two disagree, write the one that
reads back.

## Also measured, and left

- Chromium 158 has no `mask-border-*` property. `mask` resets eight longhands
  the browser does not have, so the task's second half cannot be measured
  against it and is not written: a page that writes `mask` after
  `mask-border` keeps what it wrote in both engines.
- `mask: url(a.png) center / cover no-repeat` beside `mask-image: none, none`
  computes `50% 50% / cover no-repeat, no-repeat` here and
  `50% 50% / cover no-repeat` there: the browser's computed `mask` lists an
  image for a layer whose image list it cut. 24 lines of the corpus.
- `mask: initial` beside a `mask-image` longhand: Chromium writes the eight
  longhands as the keyword `initial`, this engine writes each one's initial
  value. 24 lines, and the `mask` both compose is the same.
