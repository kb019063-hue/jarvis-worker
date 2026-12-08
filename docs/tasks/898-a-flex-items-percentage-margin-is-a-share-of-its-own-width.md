# A flex item's percentage margin and padding are shares of its own width

A percentage in a margin or a padding is a share of the containing block's
width, and for a flex item that is the flex container. Here it is taken of
the item's own width. Measured on 7 December 2026 by the landing session,
`main` at `79f3e55`, items in a row container 400px wide:

| the item | here | by the standard |
| :--- | :--- | :--- |
| `margin-left: 5%; width: 50px` | at 2.5 | 20 |
| `margin-left: 5%; width: 200px` | at 10 | 20 |
| `padding-left: 5%; width: 50px`: its content | at 2.5 | 20 |
| `margin-right: 5%; width: 50px`: the next item | at 52.5 | 70 |
| `margin-left: calc(10px + 5%); width: 50px` | at 12.5 | 30 |
| `margin-left: 20px`, for comparison | at 20 | 20 |
| `width: 50%`, for comparison | 200 wide | 200 |
| a column container, `margin-top: 5%`, for comparison | 20 down | 20 |

A gutter written `margin: 0 2%` between the cards of a row is the common
case, and it comes out a tenth of what it should be for a narrow card.

**Status:** Done in Phase 921 ([phase](../phases/921-flex-item-percentage-basis.md), [finding](../findings/921-flex-row-layout-passed-the-probe-width-as-percentage-basis.md), PR #921). All rows above and `margin-left: -5%` now resolve against `dimensions.content.width` of the flex container.

How it was seen:

```
printf '<!doctype html><body style="margin:0"><div style="display:flex;width:400px;height:20px"><div id=a style="margin-left:5%%;width:50px"></div></div>' > /tmp/flex.html
printf 'console.log(document.getElementById("a").getBoundingClientRect().left);' > /tmp/flex.js
build/litebird --run-script /tmp/flex.js /tmp/flex.html     # 2.5, where 20
```

## Files

The flex layout in `src/layout/` (where an item's box is resolved: the
basis handed to `resolve_percentages` in `src/layout/LayoutBox.cpp`), a suite
of its own.

## Described in

CSS Flexbox 1 §4.2 (percentage margins and paddings of a flex item resolve
against the inline size of its containing block); the trial of #892 in the
watch of 7 December (#898).
