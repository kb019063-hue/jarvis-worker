# Phase 1753: the stop grammar a percentage was the only position of

This phase measures and records a defect it does not mend — the shape a phase
takes when the file is claimed and the record is the part that must not wait.
`src/css/StyleResolver.cpp` held **five** open pull requests' names on
27 December 2026 (#1751, #1748, #1741, #1729, #1674, #1556), so the three-line
grammar change a fix is made of cannot be pushed from here without conflicting
with one of them. What is left in the tree instead is the diagnosis, the
measurement, a suite that pins the half of the grammar that works, the task with
the fix's shape
([task 1753](../tasks/1753-a-gradient-stop-in-lengths-paints-nothing.md)) and
the naming of a family remainder that was wrong — named in the finding, because
the row it stands in belongs to another task and `check_pr.py` refuses a pull
request that changes it.

## What was measured

`parse_gradient_stop` reads a stop's position only when the token ends in `%`;
anything else returns `false`, and `parse_linear_gradient` (and the radial and
conic parsers) answer `false` for the whole declaration on a single failed stop.
So the layer is dropped, and the box is painted with no background at all.

Seven 80 by 16 hosts in an 800x600 page, read at five x positions each, on
`main` (`940193124`):

| `background` | Chromium 158 | this engine |
| :--- | :--- | :--- |
| `linear-gradient(to right, red 0%, blue 40%)` | ramp, blue from x40 | the same |
| `repeating-linear-gradient(to right, red 0%, blue 25%)` | four stripes | four stripes |
| `linear-gradient(to right, red 0px, blue 40%)` | ramp | white, every pixel |
| `linear-gradient(to right, red 0, blue 40%)` | ramp | white, every pixel |
| `linear-gradient(to right, red 20%, blue 0px)` | ramp | white, every pixel |
| `linear-gradient(to right, red 0 40px, blue 40px 80px)` | two flat halves | white, every pixel |
| `repeating-linear-gradient(to right, red 0 10px, blue 10px 20px)` | four 20px stripes | white, every pixel |

The percentages are the whole of the working column: a ramp, a repeating ramp
of one whose stops are percentages, and nothing whatsoever when any stop's
position is a length, a unitless `0`, or one of the two numbers of a
multi-position stop. That is CSS Images 3 §3.5's three forms, two of them
missing; §3.5.2's two-position form is rejected a line earlier, by
`toks.size() > 2`.

## The shape of the fix, for whoever takes it

1. `parse_gradient_stop` keeps a position that is a `<length-percentage>` in
   both slots of a stop, and accepts three tokens for the two-position form,
   writing the second number to the stop's second position.
2. `GradientStop::position` is a `float` fraction with `-1` for "unset"; a
   length has no fraction until the gradient line's length is known, so the
   stop needs a length slot and a unit, resolved by the gradient's builder
   (`build_svg_gradient`'s sibling in `src/render/`) against the line it
   already computes — the same number the percentages multiply.
3. `fixup_gradient_stops` (§3.4.3) and `tile_gradient_stops` (§3.4.4) run on
   resolved fractions, so they follow the resolution rather than precede it;
   a mixed list — `red 0 40px, blue 50%` — is the case that proves it, since
   the clamp that creates `40px`'s successor must compare a length with a
   percentage.
4. The oracle is the table above: Chromium 158.0.8127.0 on those seven hosts,
   with the two flat halves of the fourth row at exactly x40 and the stripes of
   the last at 0, 20, 40 and 60.

## What this phase does not do

The fix, and any pixel of it. The suite it lands holds the **working** half —
the percentages — and deliberately not the broken one: an `assert` that a
length stop paints nothing would go red on whoever mends the grammar, and the
five pull requests that were editing this file are the ones likeliest to. The
hosts of the table above belong in `tests/render/reftests.json` as pages, which
another open pull request names; that is the row's test of the fix, and it is
part of taking the row.

So the tree gains four assertions about a ramp, four about a repeating period
and one control, and no pixel of the defect changes.

## Files

`src/css/StyleResolver.cpp` — unchanged; `parse_gradient_stop`'s `%` test and
`toks.size() > 2` are the two lines the fix removes.
`tests/suites/1753-a-gradients-percentage-stops-paint-across-the-box.cpp` —
nine assertions on four hosts: a ramp's stop at 40% of 80 standing at x32 with
blue to the right of it and every row carrying it, a repeating ramp of 25%
beginning again at x = 1, 21 and 41, its tail blue, and a bare host showing the
page through so that a dropped layer cannot pass as a painted one.
`docs/tasks/1753-a-gradient-stop-in-lengths-paints-nothing.md` — the row, with
the same table and the function's two offending lines.
`docs/findings/1753-a-percentage-was-the-only-position.md` — the defect, why
the suites had not seen it, and the silent cost of a dropped declaration.
