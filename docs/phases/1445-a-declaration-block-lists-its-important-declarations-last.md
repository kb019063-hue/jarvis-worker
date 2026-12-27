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

- `partition_by_importance(bool always)` — a stable partition of the stored
  entries, normal declarations first and important ones after them, run **once,
  when a parse completes**, so the block's order is frozen from then on: a
  script write (`setProperty`, a property's setter, `removeProperty`) replaces
  in place or appends at the end and never partitions again. Chromium 158's
  mutations are what fix that: parse `color: red; width: 10px; height: 20px`
  and then `setProperty('color', 'red', 'important')` and the block is
  `color, width, height` there — the important declaration does not travel to
  the end — while appending `height` to `color: red !important; width: 10px`
  (parsed as `width, color`) gives `width, color, height`.
- `apply_declarations` takes `partition_always`; the `cssText` setter and
  `element.style = text` pass it, because Chromium partitions that parse at
  **every** size: `style.cssText = 'color: red !important; width: 10px'` is
  `width, color` while the same text as a `style` attribute is `color, width`.
  The rule's own block (`StyleState::load`, the sheet's declarations) and the
  attribute parse keep the written order when the block lists one or two.
- Nothing about the cascade, the values or `getPropertyPriority` changed: the
  store keeps its application order and `finish_parse_order`'s
  `cascade_order` sort still decides which duplicates survive; the partition is
  the last thing a parse does.

`tests/suites/879-…` and `tests/suites/1278-…` pinned jsdom's / the old
engine's order for two blocks; both now pin the Chromium answer the phase
measured, with the reason in the file.

## Verification

- Six probe pages (rules, a `style` attribute, a `cssText` write,
  `element.style = text`, `insertRule`, and the mutations above) against
  `tools/watch/chrome.sh` and `build/litebird --run-script`: **61 of 61 lines
  identical** to Chromium 158.0.0. The pre-phase tree differed on **16 of the
  24** lines of the first page — the partition — and the phase's first cut (a
  read-time partition over the stored entries) still differed on **15 of the
  other 37**: a frozen order is what the browser keeps, and reading a partition
  at every listing is not the same thing. Mended 31, LOST 0.
- `tests/suites/1445-a-declaration-block-lists-its-important-declarations-last.cpp`
  (`make suite SUITE=…`): ten rules by `item()` and `cssText`, the `cssText`
  write and `element.style = text`, the attribute, the inserted rule, the
  two-property carve-out, three mutation cases, the script's own writes, and
  the value and priority that must not move.
- `make diff-collections`: 200 cases, 14,012 graded answers, 0 disagreements
  (200 **before** the frozen order was in: its `csd-update-order` question
  appends after a parse). `make diff-declarations`, `diff-computed`,
  `diff-style-api`, `diff-rules`, `diff-values`, `diff-vars`: 0 disagreements,
  ledgers exact.
- `make test`: 1,238 suites pass. `make dom-conformance`: 678/678.
  `make js-conformance`: **1,202/1,203** (one answer mended, none lost).
- `python3 tools/ci/check_docs.py --base origin/main` and
  `python3 tools/ci/check_suites.py`: 0 failures.

**Bite proof.** Taking the partition out of a parse brings back the first
page's 16 differing lines and fails the suite's first check (`c1`'s names);
partitioning at every size fails the two-property rule and attribute checks
(`c2`, `r2`), and re-partitioning on a listing after a script write fails
`csd-update-order` and the suite's three mutation checks.

## Still open

- The task's other half: a pending `margin: var(--x)` is still listed as
  `margin` rather than as its four covered longhands, duplicated or not. That is
  the representation gap Phase 1278 named, and it needs `var()` substitution
  before the longhands exist to list.
- `word-wrap`/`overflow-wrap` name aliasing stays in
  [its own task](../tasks/1278-word-wrap-and-overflow-wrap-have-separate-slots.md).
