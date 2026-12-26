# A declaration block lists its important declarations last

**Phase 1445.** A parsed declaration block lists its declarations in the order
the text was written. CSSOM §6.2 serialises one in two passes — the
declarations that are **not** important, in order, and then the important ones —
so `color: red !important; width: 10px; height: 20px` is `width, height, color`
in Chromium 158, and this engine answered `color, width, height`: `item(0)`,
`length`, `cssText`, a rule's `cssText` and the text of a `style` attribute all
put the `!important` declaration where it was typed.

Row: [`ROADMAP.md`](../../ROADMAP.md) row 38, whose differential family owns
`make diff-declarations` (200 cases, 5,930 graded answers), and the open half of
task [`docs/tasks/1256-duplicate-declarations-keep-their-first-index.md`](../tasks/1256-duplicate-declarations-keep-their-first-index.md),
which Phase 1278 left as "priority-list ordering and pending-substitution
shorthand indexing". Finding:
[1445](../findings/1445-the-important-declaration-stood-where-it-was-written.md).

## What was wrong

`Block` keeps its survivors in a vector, each at its application place, and
`finish_parse_order` (Phase 1278) stable-sorts them by the `cascade_order` a
completed parse recorded so that a duplicate occupies the place its winning
declaration was written. Nothing anywhere partitioned by importance: `Entry`
carries `important`, `is_important` decides the *value* a property reads, and
`getPropertyPriority` answers it, but the listing walks `entries` as they stand.

Chromium orders the listing by importance as well, and its answer is not quite
the standard's. Measured on Chromium 158 and jsdom 31 on the phase's probe:

| written | Chromium 158 | jsdom 31 |
| :--- | :--- | :--- |
| `width; color !important; height` | `width,height,color` | `width,color,height` |
| `color !important; width; height` | `width,height,color` | `color,width,height` |
| `margin-top !important; margin: 2px` | `margin-right,margin-bottom,margin-left,margin-top` | `margin-top,margin-right,…` |
| `color !important; margin: 1px` | `margin-top,…,margin-left,color` | `color,margin-top,…` |
| `color !important; width` (two) | `color,width` | `color,width` |

The last row is the one that matters for what a phase can claim: Chromium
answers the written order for a block of **one or two** listed properties and
the partition from three up, which is the shape of its own small-set storage;
jsdom keeps the written order throughout. Both references agree on the small
block, so this engine follows Chromium there and follows the standard (and
Chromium) everywhere else.

## What changed

`src/js/DomStyleBindings.cpp`, `Block`:

- `serialization_order()` — the entries in the order the block is listed and
  written: as they stand when one or two properties are listed, and the normal
  ones followed by the important ones otherwise.
- `listed_count()`, `listed_name()` and `text()` walk that order. `text()` is
  the block's own serialiser, with its shorthand composition, `mask`/`background`
  layer reads and the place a shorthand takes in the walk; it now iterates the
  same vector, so every rule it already carried (a shorthand standing where its
  first longhand stands, `font` at its first covered longhand) applies at the
  place the partition puts the declaration.
- Nothing about the cascade, the values or `getPropertyPriority` changed: the
  store keeps its application order, and only the read is reordered.

`tests/suites/879-important-is-not-replaced-by-a-later-normal-declaration.cpp`
pinned jsdom's order for one block (`margin-top: 1px !important; margin: 2px`);
it now pins the Chromium answer the phase measured, with the reason in the
file.

## Verification

- The probe page of the phase — ten rules, one `cssText` write and one
  `insertRule`, 24 lines — against `tools/watch/chrome.sh` and
  `build/litebird --run-script`: **24 of 24 lines identical** to Chromium
  158.0.0. The tree before the change differed on **16** of them: **mended 16,
  LOST 0**.
- `tests/suites/1445-a-declaration-block-lists-its-important-declarations-last.cpp`
  (`make suite SUITE=…`): the ten rules by `item()` and by `cssText`, the
  `cssText` write, the inserted rule, the two-property block, the script's own
  `setProperty` writes, and the value and priority that must not move.
- `make diff-declarations`: 200 cases, 5,930 graded answers, 0 disagreements,
  ledger exact.
- `make test`: 1,238 suites pass. `make dom-conformance`: 678/678.
  `make js-conformance`: **1,202/1,203** (one answer mended, none lost).
- `python3 tools/ci/check_docs.py --base origin/main` and
  `python3 tools/ci/check_suites.py`: 0 failures.

**Bite proof.** Removing `serialization_order()` from the three reads brings the
probe's 16 differing lines back and fails the suite's first check
(`c1`'s names). Making it partition unconditionally fails the two-property
checks (`c2`, and the script's `setProperty` block), which is Chromium's own
divergence.

## Still open

- The task's other half: a pending `margin: var(--x)` is still listed as
  `margin` rather than as its four covered longhands, duplicated or not. That is
  the representation gap Phase 1278 named, and it needs `var()` substitution
  before the longhands exist to list.
- `word-wrap`/`overflow-wrap` name aliasing stays in
  [its own task](../tasks/1278-word-wrap-and-overflow-wrap-have-separate-slots.md).
