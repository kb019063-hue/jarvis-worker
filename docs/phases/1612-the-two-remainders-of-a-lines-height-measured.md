# Phase 1612: The two remainders of a line's height, measured

## What was wrong

Not the engine. Row 1151 ends with two sentences that say what is still open
under it, and both had been answered by changes that landed after it was
written: Phase 1263 for the fractional strut, Phase 1158 for the atomic
`inline-flex` and `inline-grid` in a line. The row kept saying otherwise,
because nothing re-measured it.

- *two inline items of an `inline-flex` in a line (the line after is 22 where
  the browser has 20)*
- *an `inline-block` with `overflow: hidden` puts what follows at 20.46px
  where the browser has 21px*

## What changed

The row's own file, and this record. No engine code and no new suite: both
answers are already held by suites that run today.

## Verified

On `main` at `01bc640`, measured with `--run-script` on pages built for the
question:

```
block font:16px monospace; line-height:20px; width:300px
<span style="display:inline-flex"><span>a</span><span>b</span></span>x   -> block 0/20, next top 20
<span style="display:inline-flex"><span>a</span></span>x                 -> block 0/20, next top 20
```

20 is the browser's number, not the 22 the row predicted.

The fractional strut is Phase 1263's: at 16px monospace the baseline offset
was 15.54px where Chromium's strut is a whole pixel below the top of the line,
so a 20px inline-block made a 24.46px line against 25. `make suite
SUITE=tests/suites/1263-….cpp` passes and prints `the strut's baseline is
whole pixels: 25, 25, 24, 24, 13, 20, 25` — the fifth number is the
`overflow: hidden` row. `make suite SUITE=tests/suites/1158-….cpp` passes:
case 6 is the two-`inline-flex` line (next block at 20) and cases 8 and 9 the
`overflow: hidden` flex and grid boxes.

The rule itself is where CSS 2.1 §10.8.1 puts it, in `LayoutBox.cpp`'s
`inline_block_baseline`: an `inline-block` whose `overflow` is not `visible`,
or which has no in-flow line, is aligned by its bottom margin edge. Measuring
it directly, at `line-height: 20px` with a line inside the box, the same page
answers:

```
overflow:visible  height:40  -> block 40, next top 40
overflow:hidden   height:40  -> block 45, next top 45
overflow:visible  height:20  -> block 20
overflow:hidden   height:20  -> block 25
```

45 against 40 and 25 against 20: the bottom edge is the baseline in the hidden
case, which is the standard's rule, and its effect is visible.

## Not in this phase

- **The row.** Striking it is the landing session's unless `docs/rules/files.md`'s
  28 December note is in force (#1574, open when this was written). Its file
  now says both remainders are answered and names the suites, so the session
  that strikes it has the links.
- **The page the row measured.** The page the row's 20.46 came from was never
  in the tree (it was a note in #1135), so the number is answered by Phase
  1263's own page and suite rather than by that one.
