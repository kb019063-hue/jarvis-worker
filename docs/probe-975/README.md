# The 49's control, measured on Chromium 158

Run with the reference browser this sandbox can now reach:

```sh
WATCH_SANDBOX="$PWD" WATCH_STATE=/tmp/w bash tools/watch/chrome.sh .probe/h.html docs/probe-975/coverage.js > out.chrome
build/litebird --run-script docs/probe-975/coverage.js .probe/h.html        > out.head
# and the same on plain main d6b9722, in a worktree
```

`coverage.js` sweeps a triangle's vertical edge across pixel column 3 in
1/64-pixel steps, in the exact family of the branch's 49 losses —
`rgba(17,34,51,0.75)` at `globalAlpha` 0.5 and 0.75 over
`rgba(200,100,50,0.5)` — and reads the half-covered edge pixel.

## What it shows

| | cells differing from Chromium 158 |
| :--- | ---: |
| `main` `d6b9722` | **88 / 128 (69%)** |
| branch `afd792d` | **88 / 128 (69%)** |

And **main and the branch answer every one of the 128 cells identically** —
44 of 64 at `globalAlpha 0.5`, 44 of 64 at 0.75, the same cells. The branch does
not make this regime worse; it does not touch it.

Chromium's answers are **banded**: across the whole sweep its out_a takes four
values (176, 164, 152, 140 at `g = 0.5`), so its coverage is quantised in
quarter steps, while both engines sweep continuously through ~15 values. A
representative row:

```
e=3.0625  chrome 16,35,50,96   main 17,34,51,90   branch 17,34,51,90
```

## Why this is `main`'s fault and not the branch's

1. The code that produces this coverage is `m_clip_mask` / the path fill's
   coverage, and the branch does not change it: the two engines' outputs are
   **bit-identical on all 128 cells**.
2. The branch's change is in `set_pixel_safe`'s destination arithmetic. It
   cannot be reached with a different answer unless the coverage reaching it is
   different — and it is not.
3. `main` gives the browser's bytes on these 49 today only because the *page*
   places the samples where the band boundaries happen to agree; the underlying
   coverage is wrong on main by 69% of the swept cells.

The related `control.js` result is a separate main-only defect: `fillRect` with
a fractional edge gets no antialiasing at all on main (`fillRect(3.5,0,8,8)`
reads the covered pixel as the ground, 200,100,50,255, where Chromium reads
228,178,152,255), while the same coverage via a clip is antialiased and agrees.
