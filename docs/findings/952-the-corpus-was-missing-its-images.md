# Finding 952 — the corpus was missing its own images

**Phase:** [`docs/phases/952-space-and-round-and-a-corpus-missing-its-images.md`](../phases/952-space-and-round-and-a-corpus-missing-its-images.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md)
**Found by:** `make reftests`, chasing why `background-size-006` could not pass

## What was wrong

Three defects, in the order they were found, each hiding the next.

### 1. The vendoring closure never matched `url()`

`tools/reftests/vendor.py` says:

> The closure is walked from the tests, so a support image nobody points at is
> not copied, and every byte that is copied is pointed at by something that runs.

The closure was walked with

```python
LINK = re.compile(
    r"""<(?:link|img|embed|object)\b[^>]*?(?:href|src|data)\s*=\s*["']?([^"'>\s;]+)""",
    re.I,
)
```

which matches elements. **A reftest does not name its picture with an element**;
it names it in a stylesheet:

```css
background-image: url(support/1x1-green.png);
```

No `LINK` match, no closure entry, no fetch. The file was never vendored, the
page loaded a 404, and its box painted the fallback colour underneath.

`css-backgrounds/background-size-006` is that in one page. Its `.test` box is
`background-color: red` with `url(support/1x1-green.png)` at `background-size:
45px`, and its reference is a green 45×45 square. The engine painted red for
45×45 and green below — **exactly 2025 pixels**, which is 45², the whole tile.
The pixel count was the clue: nothing about the engine was off by 2025 pixels,
the picture was simply not there.

The walk was also **two hops deep**, on the reasoning that "a reference page
that pulls in a support image is still two hops at most". A test's own `url()`
is one hop, a reference naming a support image is two, and a support image that
names another is three.

### 2. 27 of the ledger's pairs could not pass, whatever the engine did

39 distinct files that vendored pages name were absent from the tree. 27 of the
145 lines of `ledger.txt` were pairs whose own page asks for one of them:

| family | pairs |
| :--- | ---: |
| `background-size-*` | 9 |
| `background-repeat-space-*` / `-round-*` | 8 |
| `background-clip-*`, `background-image-*`, `order-of-images`, `table-cell-background-local` | 9 |
| `css-color/at-color-profile-001` | 1 |

`support/aqua-yellow-32x32.png` alone is named by 34 pages and was absent, so
the whole `background-repeat` family was testing nothing.

**None of the 27 was a false pass.** A missing image makes a pair disagree, so
the scoreboard had never shown the problem — it showed it as *engine* debt. That
is the part worth keeping: a corpus defect that makes pairs fail is invisible in
a scoreboard that counts failures, and only a pixel count that equals a tile's
area says so.

### 3. `background-repeat` was missing two of its six values

`BackgroundRepeat` was `{Repeat, RepeatX, RepeatY, NoRepeat}` — the CSS 2.1
values. CSS Backgrounds 3 §3.4 adds `space` and `round`, and both were refused
by the parser, so the declaration was dropped and the layer fell back to
`repeat`. Eleven pairs state `space` or `round` and every one of them painted a
plain tiling.

The two-keyword form was worse: `background-repeat: round round` was refused by
`css_keyword_value_is_valid`, the declaration validator in `CssParser.cpp`, whose
`background-repeat` set holds single words only. The declaration never reached
the resolver at all — not a mistyped value, a dropped one.

## What fixed it

- `references()` in `vendor.py` returns what `LINK` finds **and** what `URLREF`
  finds (`url(...)`, quoted or not, and `src:`), and the walk runs to a fixpoint
  (twelve rounds, breaking when the set stops growing) instead of two. 21 files
  were fetched, the tree went from 856 to 881, and `MANIFEST.txt` still checks
  every byte against the same pinned commit `d4717eda`.
- `vendor.py --check` now also reports every file a vendored page names and the
  tree does not have. It allows one: `css-backgrounds/resources/blue.png` is a
  **404 upstream at the pinned commit**, so the reference engine has the same
  hole and the pair is legitimately the ledger's. It is listed by name in
  `UPSTREAM_ABSENT` so the check can say "these and no others".
- `BackgroundRepeatAxis` + `BackgroundRepeatAxes` carry a layer's two axes;
  `parse_background_repeat_axes` reads one or two keywords; `CssParser.cpp`'s
  value set holds the sixteen two-keyword pairs; `PaintCommand.cpp` implements
  the arithmetic.
- `parse_background_position` takes up to four tokens and measures each offset
  in from its edge keyword (`BackgroundComponent::far_edge`).

## What the arithmetic has to be right about

Three things the pairs proved, in the order they were got wrong:

1. **`space`/`round` measure the positioning area, not the painting clip.** For
   a `border-box` background the clip includes the 1px border, so a 72px box
   gave 74px and `round` stretched 32px tiles to 37 instead of 36. Every
   `round` pair disagreed by one pixel of edge — 688 pixels, at `x=42`.
2. **`round` stretches the drawn rectangle, not only the step.** 100/32 rounds
   to 3, so tiles are 33.33px wide and the third tile's right edge lands at 100.
   Advancing by the stretched width while drawing the natural width leaves a
   seam at every boundary.
3. **`space` falls back to `no-repeat` at the positioned spot**, not at the
   box's corner: a 32px tile in a 48px box fits one, and the reference centres
   it (5px in), because the initial `background-position` is `0% 0%` of the free
   space and that is the same thing as centring a single non-repeating tile.

## Verified

```
$ make reftests
  502 pairs from 808 pages rendered once each: 362 agree, 140 disagree, 0 could not be graded

$ python3 tools/reftests/vendor.py --check
  881 files match the blob ids the manifest lists
  0 file(s) a vendored page names are absent
```

`background-size-006` now paints green for 45×45 and passes; `space-1a`,
`-1c`, `-4`, `-5`, `-6`, `-7`, `background-image-cover-zoomed-1` and
`order-of-images` pass; the `round-1a`..`-1e` set pass.

## Still open

- **A gradient layer is not tiled.** `background-size`, `background-position`
  and `background-repeat` are honoured for a `url()` layer and ignored for a
  gradient, which fills its clip with one rectangle.
  `background-repeat-space-2`'s first box (a picture) matches its reference
  exactly and its second (a gradient) does not, which is that defect and nothing
  else. `background_tile_geometry` exists so both paths can read one answer; the
  gradient path was moved onto it in this phase and **taken back**, because the
  root element's layers are painted twice and tiling the second copy made eight
  pairs red, `background-margin-root` and its four siblings among them, painting
  the gradient over the root canvas. Fixing that — the root box painting layers
  the canvas already painted — is the step before the tiler can be turned on.
- **`background-repeat-round-2` and `-4`** are off by a fraction of a pixel per
  edge: the accumulated rounding of 33.33px tiles against the reference's own
  arithmetic.
- **Eleven `background-size-*` pairs** are untouched: `-009`, `-014`, `-029`,
  `-041`..`-044`, `-cover-003`, `-percentage-root`, `-with-negative-value` and
  `css3-background-size-001`.
