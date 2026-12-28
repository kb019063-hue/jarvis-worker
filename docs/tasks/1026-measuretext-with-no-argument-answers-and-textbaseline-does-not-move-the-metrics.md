# `measureText()` with no argument, and with a symbol, answers where the browser throws `TypeError`; and `textBaseline` and `textAlign` do not move what a measured text says of its box and its baselines

Found by the landing session on 10 December 2026, when it tried #1019 (a
measured text has the TextMetrics interface; Virel) beside Junco's watch.
All of it is older than #1019 and is the same with it and without it.

| in a canvas's 2D context `c` | Chromium 158 | `main` `a65a8f5` |
| :--- | :--- | :--- |
| `c.measureText()` | throws `TypeError` | an object |
| `c.measureText(Symbol())` | throws `TypeError` | an object |
| `c.textBaseline = "top"; c.measureText("x").alphabeticBaseline !== 0` | `true` | `false` |
| the same, `actualBoundingBoxAscent` less than under `alphabetic` | `true` | `false` |
| `c.font = "20px monospace"; c.textAlign = "right"; var m = c.measureText("xxxx"); m.actualBoundingBoxLeft > m.actualBoundingBoxRight` | `true` | `false` |
| `c.textAlign = "center"`: left and right within 3 of each other | `true` | `false` |

1. **The argument.** `measureText` takes one string. With none it throws
   in the browser, and a symbol cannot be made a string; here both are
   measured as some text.
2. **`textBaseline`** moves the baselines and the ascent and descent of
   the box (they are distances from the baseline the context draws at),
   and **`textAlign`** moves the box's left and right (they are distances
   from the alignment point). Here the numbers are those of
   `alphabetic` and `left` whatever the context says. The width does not
   change, in the browser or here.

**The page that found it.** 202 generated questions about `TextMetrics`
(the interface object, each of twelve members asked twelve or thirteen
ways, ten kinds of argument, twelve things about the numbers that do not
hang on the font): 132 lines differ from the browser on `main`, 26 with
#1019. Of those 26, six are what #1019 changes in two members the browser
lacks (put to the person), five are this row, and fifteen are where
`measureText` is defined (the context's own property and not the
prototype's: `docs/tasks/1009-the-canvas-interfaces-keep-their-members-on-the-object.md`)
and that those two members are there at all. The generator is in the note
in #1019 of 10 December.

Done is: the table reads as the browser's column, with a suite that holds
it, and the page above (or a wider one) loses no line that `main` has
right. `tools/watch/try.sh` runs such a page three ways.

Done in Phase 1034 ([phase](../phases/1034-canvas-measuretext-context-metrics.md),
[finding](../findings/1034-canvas-measuretext-ignored-context-state.md)):
HTML, offscreen and native context bindings now require one argument and use
`ToString`, and `TextMetrics` bounds/baseline distances are relative to the
context's alignment and baseline. The standalone regression suite covers the
argument conversions, all baseline modes, alignment, direction and unchanged
width. Both the widened page and the original 202-question page pass the
three-way Chromium comparison with no lost lines; the original page mended
five of its 26 differences (203 output lines, 0 LOST).

**Still open:** none of the failures in this task. The remaining 21
comparisons on the 202-question page concern pre-existing interface and
font-metric differences outside this row; absolute vertical measurements
continue to use the renderer's existing font metrics and baseline
approximations.
