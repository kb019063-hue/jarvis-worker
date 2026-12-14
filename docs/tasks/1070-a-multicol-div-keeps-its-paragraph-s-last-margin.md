# An open `dialog` keeps its paragraph's last margin

**The multi-column half is done** in Phase 1070: `column-count` and the
`columns` shorthand are parsed now, and a container of two or more is a
fragmentation context, so it keeps its first child's top margin inside it and
drops the last child's bottom margin — `<div style="columns:2"><p
style="margin:16px 0">` is 35 high in the browser and `columns:1` is 51, and
both read right. What the engine still does not do is *lay out* the columns;
what is left here is the `dialog`, and that is the six-to-two count below.

Found on 12 December 2026 by the landing session, on the page it wrote for
#1070 (a paragraph's user-agent margin is `1em` where it was `8px`), and
counted by that page: `pm`, 315 cases of a paragraph in four documents, 8,832
lines, `tools/watch/try.sh --files`. At #1070's head the page reports
**mended 2,087, LOST 6**, and all six lines are these two faults:

```text
   LOST standards | pm the only child of a multicol div, after a div | the block after
   LOST standards | pm the only child of a multicol div, after a div | the body
   LOST almost    | pm the only child of a multicol div, after a div | the block after
   LOST almost    | pm the only child of a multicol div, after a div | the body
   LOST quirks    | pm the only child of an open dialog, after a div | the block after
   LOST html4-quirks | pm the only child of an open dialog, after a div | the block after
```

They are `main`'s faults and not #1070's: the landing session's note
`7626546052` says so in as many words ("a vertical-rl div lets its paragraph's
margin through, and a multi-column div keeps the paragraph's last margin
(main's faults, counted by the rule; if they are all that is left at the next
head, say so and I put them to the person)"). They only became visible because
the old `8px` was too small to notice and `1em` is not.

The multi-column one, on its own:

```html
<!doctype html><html><body style="margin:8px">
<div>before</div><div style="columns:2"><p>x</p></div><div id="b">after</div>
</body></html>
```

`b.getBoundingClientRect().top` and the body's height:

| | Chromium 158 | `main` | #1070's head |
| :--- | :--- | :--- | :--- |
| the block after | `62` | `64` | `80` |
| the body's height | `73` | `76` | `92` |

The engine does not implement multi-column layout at all — nothing in
`src/layout/LayoutBox.cpp` reads `column-count` or `column-width` — so the
`div` lays its paragraph out as an ordinary block and keeps the paragraph's
last margin, where a fragmentation context drops a margin at the end of a
fragment. The `dialog` case is the same shape at a smaller size: an open
`dialog` is a fragmentation-ish context in Chromium and an ordinary block here.

**What is left at Phase 1070's head** is the `dialog` pair:

```text
   LOST quirks       | pm the only child of an open dialog, after a div | the block after
   LOST html4-quirks | pm the only child of an open dialog, after a div | the block after
```

**Done when** those two are the browser's, and a suite holds the two
numbers above. The generator is in the note `7626528010` on #1070
(`python3 gen_pm.py`, then `tools/watch/try.sh --files <dir>`).
