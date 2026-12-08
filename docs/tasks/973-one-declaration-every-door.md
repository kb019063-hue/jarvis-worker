# One declaration, every door it can be written at, by three implementations

**One declaration, every door it can be written at** since Phase 973 ([phase](docs/phases/973-one-declaration-every-door.md), [finding](docs/findings/973-what-a-value-gives-back.md)): the thirteenth differential here, and the first that asks what a declaration gives **back** rather than what it computes to. The same value — `getPropertyValue` after `setProperty`, after `cssText`, after the `style` attribute and after `insertRule`, plus `getComputedStyle`, `length`/`item`, the priority, and a `cssText` fixed point — over the declarations where a value is a structure: shorthands that must be reordered (`columns`), split (`grid-area`, `overflow`), promoted (`flex: 1` → `1 1 0%`) or normalised (`0` → `0px`, `RED` → `rgb()`), `font` with its slash, and two-axis `border-radius`.

200 pages, ten to fourteen questions each from 40, every question building its own element. The run is **4,626 answers graded, 0 excluded, 1,081 disagreements**, in **three causes** — the first lane since 894 to open rows:

- **a `columns` shorthand is kept as text and its longhands stay empty** (479 answers): `2 100px` reads `2 100px` with `column-count` and `column-width` both `''`, where both references read `100px 2` and set both longhands; `columns: 2 3` is kept where they drop it;
- **a two-axis `border-radius` is dropped** (402 answers): `50% / 25%` reads `''` through every door, and a rule loses the declaration entirely where the references keep `x { border-radius: 50% / 25%; }` — the deferral `ARCHITECTURE.md` lists, measured;
- **an unclosed `calc(` is dropped where both references keep it** (200 answers), and the specification is on the engine's side; the row says so.

**Still open:** the three rows above. **Not asked:** custom-property substitution, `@supports`/`@layer` interaction, and `revert`/`revert-layer`.

## Files

`tools/computed/values_corpus.py`, `tools/computed/diff_values.py`, `tests/computed/values-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

CSSOM §6.7 (`CSSStyleDeclaration`, `setProperty`, `getPropertyValue`, `cssText`), CSSOM §6.4 (`insertRule` and the rule list), CSS Values 3 §5 (shorthands and their serialisation), CSS Multi-column §4 (`columns`), CSS Backgrounds §5.1 (`border-radius`), `docs/phases/973-one-declaration-every-door.md`

## Note

`make diff-values` is the lane against its ledger, which holds **1,081 lines** and may only fall; `--write` rewrites it and a plain run must then report no change. `python3 tools/computed/diff_values.py --verbose` prints every graded answer with the question that produced it. `grading.vacuous()` runs here as it does in the other twelve lanes.
