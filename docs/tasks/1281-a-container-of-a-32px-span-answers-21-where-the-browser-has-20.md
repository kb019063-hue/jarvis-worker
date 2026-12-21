# A container of a 32px span answers 21 where the browser has 20

**Loss row of watch pull request #1281, written down under "A loss of its
own, written down" (docs/rules/landing.md).** From20 December 2026, when
`#1276` (head `770a53b`) lands, the engine answers the height of a
container that holds a `font-size: 32px` span at `line-height: 20px` as
`21` (and `31`/`51`/`61`, `26` for the inline-flex following sibling)
where Chromium 158 answers `20`/`30`/`50`/`60`/`20`.

Every lost case (13 lines, all one pattern — the container height, and the
following sibling's top, of a `font-size: 32px` `<span>` inside a
`line-height: 20px` container), by container type on the `fx` sweep page:

| # | container | case | Chromium 158 | engine from then on |
| - | - | - | - | - |
| 1 | flex row | container height | 20 | 21 |
| 2 | flex row | container height | 30 | 31 |
| 3 | flex row | container height | 50 | 51 |
| 4 | flex column | container height | 20 | 21 |
| 5 | flex column | container height | 30 | 31 |
| 6 | flex column | container height | 50 | 51 |
| 7 | grid | container height | 20 | 21 |
| 8 | grid | container height | 30 | 31 |
| 9 | grid | container height | 50 | 51 |
| 10 | inline-flex | following sibling top | 20 | 26 |
| 11 | 2-column grid | container height | 20 | 21 |
| 12 | 2-column grid | container height | 30 | 31 |
| 13 | 2-column grid | container height | 50 | 51 |

Counts: across the three trial pages of `#1276`'s head (871 lines),
**mended 372, lost 13** (28.6 : 1). The row's own page: `main 20` wrong,
with it `18`, mended `2`, lost `0`. The wide probe: `main 26`, with it
`7`, mended `19`, lost `0`.

Why: `main` answered `20`/`30`/`50`/`60` only because it left the `<span>`
unlaid-out with a `0x0` box; `#1276` blockifies the `<span>` (Chromium
158 does the same, CSS Display 3 §2.7), and the blockified item carries
`main`'s own block line-box answer for `font-size: 32px; line-height: 20px`
— a plain block on `main` itself answers `21.078` (the control), so the
fault under the loss is `main`'s line-box arithmetic, not the blockify.

The note that has the page: Virel's trial note on `#1276`, comment
`7895967938` of 20 December 22:39 UTC (`tools/watch/try.sh` against
Chromium `158.0.8127.0`; the page is `docs/probe-1276/fx.html`, graded
`781` lines / `261` cases). `#1160`, the pull request this one returns,
went back on 16 December for the same page's height losses and came back
with its mends; the phase of `#1276` names where these thirteen come from
and what stands in them (`docs/phases/1276-an-inline-element-that-is-a-flex-item-has-a-rectangle.md`).
