# Since Phase 991 the rectangle of an inline box that has padding and is broken over two lines begins left of its line: `getBoundingClientRect()` of a `span` with `padding: 3px` around a box, a `<br>` and a box is 3 further left and 6 wider than in the browser

Found by the landing session on 10 December 2026, when it tried #991 (an
inline box takes a negative and a percentage margin, and its rectangle is
the border box; Swift) again after Junco's watch of 9 December had landed
it. `main` just before #991 (`3cdd910`) has these lines as Chromium 158 has
them, and `main` with it (`3313640`) has not: #991 mends 457 lines of the
page below and loses 58. The note in #991 (10 December) asks its agent for
the mend; this row is here so that it is not forgotten if no mend comes.

```html
<!doctype html><style>html,body{margin:0}body{font:16px/20px monospace}.w{position:absolute;left:100px;top:100px;width:200px}.b{display:inline-block;width:30px;height:10px;background:#888}</style>
<div class="w" id="w"><i class="b"></i><span id="s" style="padding:3px"><i class="b"></i><br><i class="b"></i></span><i class="b"></i></div>
```

`var b = s.getBoundingClientRect(), w0 = w.getBoundingClientRect();` then
`b.left - w0.left` and `b.width`:

| | Chromium 158, and `main` before #991 | `main` since #991 |
| :--- | :--- | :--- |
| `padding: 3px` | `0 63` | `-3 69` |
| `padding-left: 10%`, `margin-left: -20px` | `0 60` | `-20 80` |

The box's second part, after the break, begins at the line in the browser:
the left padding belongs to the first part only. Here the rectangle now
begins to the left of the line by that padding.

**The page that found it.** 1,400 inline boxes, generated: four contents (a
box 30 by 10, two of them, nothing, a box and a `<br>` and a box) by five
sides (`margin-left`, `-right`, `-top`, `-bottom`, `margin`) by fourteen
values (`0`, `5px`, `-5px`, `-20px`, `20px`, `10%`, `-10%`, `50%`, `-50%`,
`1em`, `-1em`, `auto`, `calc(10px - 5%)`, `100%`) by five decorations
(none, `padding:3px`, `border:2px solid`, padding and border,
`padding-left:10%`), seven lines of each: 9,800 lines. Before #991 4,172
are as the browser has them, with it 4,571. All 58 lost lines are the left
edge and width of the content "a box and a break": 54 with `padding:3px`,
4 with `padding-left:10%`. With a border, and with padding and border
together, `main` was wrong before #991 and is wrong now, so the mend is
wider than the 58: 5,229 lines of the page still differ, among them every
`top and height` of a broken box. The generator of the page is in the note
in #991.

**Done when** `tools/watch/try.sh DIR/i991 "inline "` says `LOST 0` against
`main` and the 58 lines read as the browser's, with a suite that holds the
two rectangles above.
