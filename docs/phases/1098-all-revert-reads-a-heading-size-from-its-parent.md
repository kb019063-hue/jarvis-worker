# Phase 1098 — `all: revert` reads a heading's size from its parent

Row "`all: revert` drops what the user-agent sheet sets, except `display`" (task 861)
lists the sizes of a reverted heading. This phase takes the font size; the row
stays open for the `td` `vertical-align`.

## What was wrong

For `font-size`, a reverted element takes its value from the reader's own sheet
(`h1 { font-size: 2em }`). When that value is relative, the chain walk has to
go on to the parent, the way a written `font-size: 2em` does. The revert branch
pushed the relative value and then ended the walk, so the value was taken against
the default 16px. `h1` read 32px in a 30px parent, where Chromium 158 and jsdom 31
read 60px. `font-size: revert` written alone took the same path.

## Change

The revert lookup is one helper, `revert_size`, used by both `all: revert` and
`font-size: revert`. A relative sheet value is pushed onto the chain and the walk
goes on; an absolute one ends it; no sheet value leaves the size to inherit.

## Measurement

Under `.r { all: revert }` in a 30px parent (font size, margin-top):

| element | Chromium 158 / jsdom 31 | engine before | engine now |
|---|---|---|---|
| `h1` | 60px, 40.2px | 32px, 21.44px | 60px, 40.2px |
| `h2` | 45px, 37.35px | 24px, 19.92px | 45px, 37.35px |
| `h3` | 35.1px | 18.72px | 35.1px |
| `small`, `sub`, `sup` | 25px | 13.3333px | 25px |
| `h1` with `font-size: revert` | 60px | 30px | 60px |

`font-size: revert-layer` in a style attribute is not changed: it keeps `main`'s
answer (it inherits). The Lander's 05:02 note (28 lines of `rv` lost on
`d9bbbc2`) was that the revert path also took `revert-layer` to the user-agent
sheet; the lost lines are exactly those, and this change keeps `revert-layer` on
the path `main` takes. `revert-layer` with no author rule is still 16px where the
browser gives 32px: that is `main`'s answer too, and not a loss.

The `td` `vertical-align` (`middle` in both references, `inherit` in the engine)
is a separate step and is not changed here.

## Suite

`tests/suites/1098-all-revert-reads-a-heading-size-from-its-parent.cpp`.
