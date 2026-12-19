# Finding 1253 — The content area stood at the top of its line

- **Phase:** [1253 — an inline box's content area stands in its half-leading](../phases/1253-an-inline-boxs-content-area-stands-in-its-half-leading.md)
- **Task:** [An inline box's rectangle is as tall as its line-height, where Chromium 158 gives the font's own height](../tasks/990-an-inline-boxs-rectangle-is-a-line-height-tall.md) (row 116, the residue Phase 1212 left)
- **Suite:** `tests/suites/1253-an-inline-boxs-content-area-stands-in-its-half-leading.cpp`
- **Date:** 2026-12-19

## What a page saw

Phase 1212 made an inline element's rectangle its content area — the face's
ascent and descent — and left that area standing where the line had put the
fragment: at the top of the line box. Every browser that has ever rendered a
`line-height` bigger than its font puts it half-way down the leading:

```html
<div style="font:16px monospace;line-height:30px"><span id=s>one</span></div>
```

```text
                      Chromium 158   main 96a5095   Phase 1253
the span's y                   5          0              5
the span's height             19         19             19
```

The same page with `line-height: 44px` is `12` in Chromium where it was `0`,
and with `line-height: 12px` (a negative leading) `-4` where it was `0`. It is
CSS 2.1 §10.8.1's half-leading, and the browser takes the floor of the finished
coordinate: `12.5` into a line is `12`.

## Why the obvious change was withdrawn once

Phase 1212 built this and took it out: an inline's `y` then reads the **face**,
and the face is the host's. CI's monospace gives an 18px content area in a 20px
line where this sandbox's gives 19, so a box at `0` here is at `1` there, and
four landed suites pinned the number this host produced. The row said what to
do about it — *make those suites measure the face first, as 1175 does* — and
that is the other half of this phase: `1156`, `1175`, `1195` and `1196` now
derive the offset from a span they measure at run time (or from the box they
are measuring), so the same expectation holds on both hosts.

The check that it does: `inline_content_height` answering Liberation Mono's
metrics for a family naming `mono` — CI's 18px area — fails all four suites
before the mending and passes all 1,108 after it.

## The one thing not to undo

`line.rect.height` is the basis of the leading, **not** the element's own
`line-height`. A span with `line-height: 30px` inside a 12px div grows the line
box to 30, and Chromium centres it in the 30 it grew; a span with
`line-height: 8px` inside a 12px line is centred in the 12, and stands at the
line's top. Using the element's own line-height instead gets both of those
cases wrong and every ordinary one right, which is the shape of a regression
that hides.
