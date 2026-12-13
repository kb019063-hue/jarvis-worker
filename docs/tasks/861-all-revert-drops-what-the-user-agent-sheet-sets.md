# `all: revert` drops what the user-agent sheet sets, except `display`

**Still open.** Phase 893 made `all` and a property written alone answer from the user-agent layer in both cascades, and the numbers the reader answers are now its own sheet's -- an `h1` reads `32px` and `21.44px`, a link `rgb(0, 0, 238)`, a `td` `1px`, as the plain element of the same page does, where the row's table measured 28px/16px/`#0066cc`/`0px`. See [the phase](../phases/893-all-revert-reaches-the-user-agent-sheet.md). What is left is the 26-kinds page: 30 of its 78 elements laid out as the plain element on `a3f2a3d` (10 on `main`), and it has not been brought to 78.
`all: revert` gives a subtree its default look back: every property rolls
back to what the user-agent sheet says of that element. Until Phase 817
`all` was read by nobody, so the element kept that look. Since then
`display` is rolled back to the sheet (Phase 817's last mend), and every
other property lands where `all: unset` puts it. Measured on 6 December
2026 by the landing session, `main` before #817 and #837 (`48e6d7a`)
against `main` after (`ddf2c69`), each element with `class=r` under
`.r { all: revert }`:

| element | `getComputedStyle` before | after | a browser |
| :--- | :--- | :--- | :--- |
| `h1` | `32px`, weight `700`, margin-top `21.44px` | `16px`, `400`, `0px` | as before |
| `p` | margin-top `16px` | `0px` | as before |
| `ul` | margin-top `16px`, padding-left `40px` | `0px`, `0px` | as before |
| `b`, `strong` | weight `700` | `400` | as before |
| `i` | `italic` | `normal` | as before |
| `a href` | `rgb(0, 0, 238)`, `underline` | `rgb(0, 0, 0)`, `none` | as before |
| `pre` | `monospace`, `white-space: pre`, margin-top `16px` | `serif`, `normal`, `0px` | as before |
| `blockquote` | margin-left `40px` | `0px` | as before |
| `td` | padding-left `1px` | `0px` | as before |
| `small` | `13.3333px` | `16px` | as before |
| every one of them | its `display` | the same `display` | the same |

Layout follows for the box properties: the `h1` of that page stood at y 16
and stands at y 8, the `p` at 67 and now at 43, with their margins gone.
Paint keeps the type and the colour it had (the link is still drawn
`#0066cc`, the `b` at its bold width), so what is read back is also not what
is drawn.

A property written alone was no better before, and is the same now:
`font-weight: revert` on an `h1` answers `400`, `font-size: revert` `16px`,
and `margin: revert` on a `p` `0px`, where the sheet says `700`, `32px` and
`16px`. `revert` is answered like `unset` for every property but `display`.
What Phase 817 changed is that `all` now reaches every property with it,
where before it reached none.

**Also open: what the element inherits.** `revert` of a property the
user-agent sheet does not set is `unset`, so an inherited property takes its
parent's value. Measured on 7 December 2026 by the landing session, `main` at
`79f3e55`: in `<div style="color: rgb(200,0,0); font-size: 30px; font-style:
italic; text-align: right; line-height: 50px; letter-spacing: 2px">` a
`<span class=r>` is told `rgb(0, 0, 0)`, `16px`, `normal`, `start`, `normal`
and `normal`, the initial values, and is painted in the parent's colour 59.5
wide where the plain `span` beside it is 54.2. Of thirty pairs, each `all`
case beside the element it should equal in such a parent, 5 are told as their
pair, 6 are laid out as it and 3 painted as it. Whoever mends this row asks
in a parent that sets what is inherited, and not only directly under `body`:
#893 answered a property missing from the sheet with its initial value in
both cascades, and the text that was painted `#c80000` at 30px came out
`#000000` at 16px (sent back on 7 December, in #893).

**With Phase 893, and what it leaves.** Measured on 8 December 2026 by the
landing session against Chromium 158 (`tools/watch/try.sh`): 280 cases, an
element of thirty kinds under `all: revert`, `all: unset` or one property
reverted, alone, over an author rule and after earlier declarations of its
own rule, in a parent that sets what is inherited; 21 properties read of
each, and its text as painted. Whole cases as the browser has them: 149
before Phase 893 and 232 with it. Text painted in the browser's colour: 134
of 280 and 264. Laid out as the plain element beside it: 21 of 39 and 36.
The author's rectangle and border are no longer painted under `revert` and
`unset`. Left, each in a case that was wrong before it as well:

- an `h1`, `h2` or `h3` under `all: revert` in a parent of 30px reads
  `32px`, `24px`, `18.72px` and margins to match, the sizes of a 16px
  parent, where the plain element beside it reads `60px`, `45px`, `35.1px`
  and both are laid out so; `small`, `sub` and `sup` read `13.3333px` where
  `25px`. The reader's table holds lengths where the sheet has `em`;
- a `ul` or `ol` under `all: revert` reads `margin-left: 40px` beside its
  `padding-left: 40px`, where the plain one reads `0px` and `40px`;
- a `td` or `th` reads `vertical-align: inherit` where `middle`;
- `all: inherit` over an author rule reads `border-top-width: 3px` where
  `0px`, and still paints the author's border and background.

(A `td` under `all: revert` reads `padding: 1px`, as the plain `td` does
and as HTML's sheet has it; Chromium reads `0px` there, and is not followed.)

How it was seen:

```
printf '<!doctype html><style>.r{all:revert}</style><h1 id=h class=r>h</h1><p id=p class=r>p</p><b id=b class=r>b</b>' > /tmp/rev.html
printf 'for (const id of ["h","p","b"]) { const c = getComputedStyle(document.getElementById(id)); console.log(id, c.display, c.fontSize, c.fontWeight, c.marginTop); }' > /tmp/rev.js
build/litebird --run-script /tmp/rev.js /tmp/rev.html
# after:  h block 16px 400 0px | p block 16px 400 0px | b inline 16px 400 0px
# before: h block 32px 700 21.44px | p block 16px 400 16px | b inline 16px 700 0px
```

## Files

`src/css/StyleResolver.cpp` and `src/js/DomStyleBindings.cpp` (where `all`
is expanded and `revert` is answered in each of the two cascades: what is
done for `display` is what every property wants, the user-agent sheet's
declaration applied again, for `all` and for a property written alone),
a suite of its own with one element of each kind above.

## Described in

CSS Cascading and Inheritance 5 §7.3.1 (`revert` rolls the cascade back to
the previous origin); the notes of 6 December in #817 (05:20 UTC, where
`display` was named, and the one of this watch).

**Done in Phase 1085:** `margin-left` under `all: revert` for `ul`, `ol` and `dl`: the reader's fallback gave them 40px, where the browser has it as padding and has no margin on a `dl` (see [phase 1085](../phases/1085-all-revert-gives-a-list-no-margin-left.md)). Still open: an `h1`, `h2` or `h3` under `all: revert` in a 30px parent reads the sizes of a 16px parent (32px, 24px, 18.72px, against 60px, 45px, 35.1px); `small`, `sub` and `sup` read 13.3333px where 25px; a `td` reads `vertical-align: inherit` where `middle`. Found beside it, and not a row yet: a plain `ul`'s `li` is at 8px in layout where Chromium has 48px.

**Done in Phase 1098:** the `font-size` of a reverted heading and `small`, `sub` and `sup`: the sheet's relative size is taken against the parent, and `font-size: revert` alone too (see [phase 1098](../phases/1098-all-revert-reads-a-heading-size-from-its-parent.md)). Still open: the `td` `vertical-align` (`inherit` read where the references read `middle`).
