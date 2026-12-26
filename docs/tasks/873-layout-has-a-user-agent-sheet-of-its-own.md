# Layout has a user-agent sheet of its own: a list has no marker and no indent, a `form` is inline, an `hr` is nothing

The engine has two user-agent sheets. `getComputedStyle` reads the HTML
standard's (`kElementDefaults`, `src/js/DomStyleBindings.cpp`). Layout and
paint read a short one of the engine's own
(`StyleResolver::default_user_agent_stylesheet`, `src/css/StyleResolver.cpp`):
it makes `div`, `p`, the six headings, `ul`, `ol`, `li`, `pre`, `blockquote`,
`details`, `summary` and six sectioning elements blocks, gives sizes to `h1`,
`h2`, `h3` and `p`, and leaves every other element inline with no margins. So an ordinary document is
drawn without the look the standard gives it, and a script that asks is told
the look is there. The comment above `kElementDefaults` says the two differ
(since 13 November 2026, `980da4af`). Every differential lane asks
`getComputedStyle`, which is why none of them has seen it.

Measured on 7 December 2026 by the landing session, `main` at `966c74d`, each
element asked both ways on one page: `getBoundingClientRect` for what was laid
out, `--dump-paint` for what is drawn, `getComputedStyle` for what a script is
told.

| element | laid out and drawn | `getComputedStyle`, which is the standard's |
| :--- | :--- | :--- |
| `ul`, `ol` | no margins, `padding-left` 0, no marker: `<ul><li>one</li><li>two</li></ul>` is two bare lines at the page's edge, and an `ol` has no numbers | margins `16px`, `padding-left: 40px`, `list-item`, `disc` and `decimal` |
| `form`, `aside`, `figure`, `figcaption`, `fieldset`, `legend`, `dl`, `dt`, `dd`, `address`, `center`, `hgroup`, `menu`, `dir`, `search`, `listing` | inline: `<form>a</form><form>b</form><aside>c</aside>` is one line, `abc`, and `<dl><dt>term</dt><dd>definition</dd></dl>` is `termdefinition` | `block`, with `dd`'s `margin-left: 40px`, `figure`'s `16px 40px`, `fieldset`'s `2px` and `0.75em` |
| `hr` | no box: its rect is all zero, nothing is painted, and the block after it starts where the block before it ended | `block`, margins `8px`, a `1px inset` border |
| `h1` | 28px, margins 16px | `32px`, `21.44px` |
| `h2` | 22px, margins 12px | `24px`, `19.92px` |
| `h3` | 18px, margins 10px | `18.72px`, `18.72px` |
| `h4`, `h5`, `h6` | 16px, not bold, no margins | `16px`, `13.28px`, `10.72px`; `700`; margins `21.28px`, `22.18px`, `24.98px` |
| `p` | margins 8px | `16px` |
| `blockquote` | no margins | `16px 40px` |
| `pre` | no margins | `16px 0` |
| `small`, `sub`, `sup`, `big` | 16px | `13.33px` for the first three, `19.2px` |
| `u`, `ins`, `s`, `del` | no line is drawn | `underline`, `line-through` |
| `mark` | no background | `rgb(255, 255, 0)` |
| `a[href]` | `#0066cc` | `rgb(0, 0, 238)` |
| `code` | a background, `#f1f5f9`, that no browser's sheet has | none |
| `td`, `th` | no padding | `1px` |

In 24 of the 40 elements asked, one of margin, padding and type size differs
between the two, before the lines, the colours and the inline blocks are
counted. What was measured and agrees: the bold of `b`, `strong` and `th`,
the monospace of `pre`, `code` and `kbd`, a table's `2px` spacing, and the
`display` of the blocks the short sheet names.

Neither sheet has two things the standard's has: `center` does not centre
(`text-align` is `start` in both), and `q` has no quotation marks
(`getComputedStyle(q, '::before').content` is `normal`).

**Still open:** none of this task's five steps. The separate `center` and
`q` discrepancies above are not part of it.
One sheet is the end: layout reads what `getComputedStyle` reads. The steps
that can each land alone:

1. ~~the elements that are blocks in the standard are blocks in layout (`form`,
   `aside`, `figure`, `fieldset`, `dl`, `dt`, `dd`, `address`, `hr` and the
   rest of the second and third rows of the table)~~ — **done in Phase 1229**;
2. ~~the margins, the padding and the type sizes of the standard, for
   headings, `p`, `blockquote`, `pre`, lists, `dd`, `small` and the others.
   Every page of the corpora that has a heading or a paragraph moves with
   this one, so the reference numbers are measured again in the same pull
   request~~ — **done in Phase 1299**;
3. ~~a list item has a marker: `display: list-item` makes the marker box,
   `list-style-type` says what is in it (`disc`, `circle`, `square`,
   `decimal`, the nesting rules of the sheet), outside the principal box~~ —
   **done in Phase 1238**;
4. ~~`u`, `ins`, `s`, `del` are drawn with their lines, `mark` with its
   background, `a[href]` in the standard's colour, `code` without one~~ —
   **done in Phase 1438**;
5. ~~`hr` is a box with its border~~ — **done in Phase 1399**.

How to ask both on one page, for any element `T` (the first is what was laid
out, the second what a script is told; they are to agree):

    <div class=c id=c style="padding:1px"><T id=e><span id=s>mmmmmmmmmm</span></T></div>

    const R = id => document.getElementById(id).getBoundingClientRect();
    const c = R('c'), e = R('e'), cs = getComputedStyle(document.getElementById('e'));
    e.top - c.top - 1        // margin-top as laid out   cs.marginTop
    e.left - c.left - 1      // margin-left              cs.marginLeft
    R('s').left - e.left     // padding-left             cs.paddingLeft
    R('s').width / R('ref').width * 16   // type size    cs.fontSize

`ref` is a `span` with the same ten letters in a plain `div`, and the page's
font is `monospace`, so the widths are the type sizes. For `display`, two of
the element after each other: they are on one line exactly when layout takes
them for inline.

## Files

- `src/css/StyleResolver.cpp`: `default_user_agent_stylesheet()`, the sheet
  layout reads.
- `src/js/DomStyleBindings.cpp`: `kElementDefaults`, the standard's, and
  `default_display()`.
- `src/layout/LayoutBox.cpp`: the marker box of a list item.
- `tests/reference/corpus/`, `tests/render/`: the pages whose numbers move;
  `tests/render/reftests.json` also holds the focused `hr` pixel case.
- `tests/suites/1229-the-elements-the-standard-makes-blocks-are-blocks-in-layout.cpp`:
  the block-flow check accounts for the 2px `hr` border box.
- `tests/suites/1399-hr-has-the-user-agent-border.cpp`: used style, geometry
  and paint checks for step 5.
- `tests/suites/1438-inline-elements-use-the-standard-user-agent-styles.cpp`:
  used styles and paint for step 4.
- `docs/phases/1438-the-layout-sheet-draws-the-standard-inline-styles.md` and
  `docs/findings/1438-the-layout-sheet-left-out-inline-styles.md`: step 4.
- `README.md`, "Built-in User-Agent Stylesheet": it says lists are styled.

## Described in

- [`all: revert` drops what the user-agent sheet sets](861-all-revert-drops-what-the-user-agent-sheet-sets.md):
  the same two sheets, seen from `revert`.
- `docs/phases/774-an-absolutely-positioned-box-with-no-offsets-takes-its-static-position.md`,
  "What is still open": the paragraph's 8px, which is the fourth row from the
  end of the table.

## Note

Found on 7 December 2026 while the landing session tried #774 with a list in
the page. Nobody's step back: the two sheets are as old as `getComputedStyle`.
No lane can see it, because each lane asks one of the two; the lane that
would is one page asked both ways, as above.

**Done in Phase 1130:** the lists of step 2: `ul` and `ol` have the standard's 16px vertical margins and 40px indent in layout, and a list inside a list has no vertical margin (see [phase 1130](../phases/1130-a-list-has-the-standards-indent-in-layout.md)). Still open: the markers, `dl`, `dd` and the other elements of step 1 and 2.

**Done in Phase 1146:** `blockquote` has its 16px vertical margin and 40px side margins in layout, and `pre` has its 16px vertical margin (see [phase 1146](../phases/1146-a-blockquote-and-a-pre-have-the-standards-margins.md)). Still open: the headings' layout sizes, `dl`, `dd`, `small` and the others of step 2, the markers, and step 1.

**Done in Phase 1229:** step 1: `form`, `aside`, `figure`, `figcaption`,
`fieldset`, `legend`, `dl`, `dt`, `dd`, `address`, `center`, `hgroup`, `menu`,
`dir`, `search`, `listing` and `hr` are blocks in layout — two of the same
element after each other stand one line apart, `dt` stands above `dd`, and `hr`
has a box in the flow (see [phase 1229](../phases/1229-the-elements-the-standard-makes-blocks-are-blocks-in-layout.md)).
Still open: their margins and padding and the rest of step 2, the markers, and
steps 3, 4 and 5.

**Done in Phase 1238:** step 3: a list item has a marker — the layout sheet
says `list-item` for `li` and carries the standard's list-style rules, the
marker box stands outside the principal box (its inline-end edge at the item's
border edge, on the item's first line), `disc`, `circle`, `square` and
`decimal` are drawn with the sheet's nesting rules and the list-item counter,
`none` draws nothing, and `list-style` is a shorthand the layout cascade now
expands (see [phase 1238](../phases/1238-a-list-item-has-a-marker.md)).
Still open: the margins and padding and the rest of step 2, the keywords
whose marker is their own text (`lower-alpha` and the rest), and steps 4
and 5.

**Done in Phase 1299:** step 2: the margins, the padding and the type sizes —
the six headings carry the standard's em sizes, em margins and bold, `figure`,
`dl`, `dd`, `menu` and `dir` their margins and indents, the nested-list
margin rule is the standard's `:is()` form, `small`/`sub`/`sup` and `big`
carry the relative keywords, and `fieldset` and `legend` their padding (see
[phase 1299](../phases/1299-the-layout-sheet-carries-the-standards-margins-and-type-sizes.md)
and [finding 1299](../findings/1299-the-sheet-gap-was-narrower-than-the-table-said.md) —
the 7 December table's gap had already been half closed by Phases 1070,
1130 and 1146, and `td`/`th` already had their 1px from the cellpadding
hint). The corpora moved not at all: the reference pages pin their styles.
Still open: steps 4 and 5.

**Done in Phase 1399:** step 5: the layout sheet now gives `hr` the standard
1px inset border and `color: gray` (the border's `currentColor`), so the
40px content width has a 42×2 border box and paints dark `#404040` above light
`#bfbfbf` (see [phase
1399](../phases/1399-the-standard-hr-border-is-painted.md) and [finding
1399](../findings/1399-the-hr-border-was-absent.md)). The flow suite from
Phase 1229 now records the border's two pixels below `hr`; a focused suite
and render reftest cover the style and paint. Step 4 remained open at this
phase.

**Done in Phase 1438:** step 4: layout now draws the standard underlines for
`u` and `ins`, the line-throughs for `s` and `del`, `mark`'s yellow background
and black text, and `a[href]` in the standard `#0000ee` link blue; `code` no
longer has the engine-only background. The focused suite checks each used
style and the resulting lines, link color, and mark background. Together with
step 5 from Phase 1399, all five steps are complete.
