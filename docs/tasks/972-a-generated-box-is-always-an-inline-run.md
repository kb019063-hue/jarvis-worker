# A generated box is always an inline run: `display: block`, a height, a vertical margin and `clear` do nothing on `::before` and `::after`, and a clearfix does not contain its floats

Found by the landing session on 8 December 2026 beside the trial of #930
(`getComputedStyle` for `::before` and `::after`), and older than it: `main`
at `0870c98` and every pull request of that watch answer alike.

**One matter with `docs/tasks/930-a-block-level-generated-box-is-not-counted-in-the-elements-height.md`**, which #930 wrote from
the same trial and which landed in the same lot: that row has the
element's height, this one has what it does not ask (`clear`, and a
clearfix that contains its floats). Whoever claims one claims both.

A string-valued `content` makes an inline run before or after the element's
children (Phase 215), and what the generated box's own rule says of its
`display`, its size, its margins and `clear` is not laid out. So the
commonest idiom of a style sheet does nothing:

```html
<style>.cf::after { content: ""; display: block; clear: both }</style>
<div class=cf><div style="float:left; width:50px; height:40px"></div></div>
<div>next</div>
```

In Chromium 158 the first block is 40px high and "next" begins under the
float. Here it is 0 high and "next" is painted at the top, over the float.

The claim of
[Phase 1305](../phases/1305-a-generated-box-is-laid-out-as-what-its-rule-says.md)
measured this page on the `main` of 21 December and the whole table answered
Chromium 158.0.8127.0: Phases 990, 1129 and 1263 had carried every line of
it, the row's seven lines and the floated one included, and the floated
generated box is painted now, on the line of the text it floats beside. The
two probes of the phase (this page, and the suite's page, where the lines
are 19px ones) answer the browser on all eleven and all twelve cases, and
the suite
(`tests/suites/1305-a-generated-box-is-laid-out-as-what-its-rule-says.cpp`)
pins the twelve.

The page: each block below in a body of 800px, `font: 10px/12px monospace`,
one after the other; the box of the element (left, top, width, height) by
`getBoundingClientRect()`. Its height is what tells.

| the element and its rule | Chromium 158 | here |
| :--- | :--- | :--- |
| the clearfix above | 40 high | 0 |
| `<div>one</div>`, `::before { content: "x"; display: block }` | 24 | 12: "x" is painted on the line of "one" |
| `::after { content: "y"; display: block; height: 30px; width: 50px }` | 42 | 12 |
| `::before { content: ""; display: block; height: 20px }` | 32 | 12 |
| `::before { content: "m"; display: block; margin: 10px 0; text-align: right }` | 34 | 12 |
| `::before { content: "li"; display: list-item }` | 24 | 12 |
| `::before { content: "tb"; display: table }` | 24 | 12 |
| `::before { content: "ib"; display: inline-block; width: 40px; height: 20px }` | 20 | 22 |
| `display: flex` on the element, `::before { content: "1" }` and `::after { content: "3" }` | 12 | 13 |

An absolutely positioned generated box is placed (`::after { content: "ab";
position: absolute; right: 0; top: 0 }` is painted at the right edge). A
floated one is not painted at all: with `::before { content: "fl"; float:
right }`, `--dump-paint` draws no `fl`.

**Still open:** the floated generated box's own rectangle — `10.6719x20`
here, `10.0781x19` in the browser, on the page of Phase 1305, where a real
floated element of the same text answers the browser to the fourth decimal
on that page and on the row's own `10px/12px` one
([finding](../findings/1305-a-floated-generated-box-is-bigger-than-its-text-should-make-it.md)).
It costs the row nothing the table asks: the float still stands at the
right edge of its line and the text beside it is where the browser puts
it. The computed style of a generated box is another row
(`docs/tasks/799-getcomputedstyle-does-not-answer-for-before-or-after.md`,
#930).
