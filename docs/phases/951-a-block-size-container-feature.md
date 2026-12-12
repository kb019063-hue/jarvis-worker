# A block-size feature is evaluated in a container query

**Phase 951, finding 951, task row 103.** CSS Conditional 5 §6.1 splits a size
feature by axis. An `inline-size` container answers only its inline axis: a
`min-height` in it is *unknown*, and no query container is selected. A `size`
container answers both, and a block-axis feature is then true or false against
the container's block size. Phase 876 read the prelude whole and made every
block-axis feature unknown — right for the first case, wrong for the second:

```html
<div id=c style="container-type: size; width: 500px; height: 500px"><div id=a>a</div></div>
<style>@container (min-height: 100px) { #a { color: rgb(1,2,3) } }</style>
```

`#a` is inside 500px of block size, well over the 100px asked for, and the rule
applied nothing. Both readers were wrong: the cascade layout and paint use, and
the one behind `getComputedStyle`. A `size` container with 500px of width and no
declared height was equally silent.

## What changed

**1. The axis decides which container may answer.** `container_condition_block_axis`
walks a parsed condition and reports whether any of its features is about the
block axis. That one bit is what the two readers consult before asking a
container, because it changes which containers are eligible:

```cpp
const bool qualifies = block ? ct == ContainerType::Size
                             : (ct == ContainerType::InlineSize || ct == ContainerType::Size);
```

Before, both readers accepted `InlineSize || Size` and then refused the feature
outright, so the narrowest container kind was never even considered.

**2. A container's block size is read, not assumed.** `fast_height_px` sits
beside `fast_width_px` and reads a declared `height` the same way: the element's
own inline style first, then the last author rule that sets it. The resolver had
no block size to offer a cascade — it reads styles before there is a box tree, and
the reading that follows one is the script-facing reader — so the declared height
is what a block-axis condition is tested against, exactly as the declared width
already was for the inline axis.

**3. An indefinite axis stays unknown, not zero.** A `size` container that
declares no height has no definite block size, and a size feature against an
indefinite axis is unknown (CSS Conditional 5 §6.1). Both readers answer "no
query container" for it rather than evaluating a bound against `0`. That case is
in the suite, because a plausible wrong fix here is to treat a missing height as
zero and make `min-height: 1px` false rather than unknown.

**4. Both readers, one rule.** `StyleResolver::query_container_size` now returns
an inline/block pair for the axis asked about, cached; `query_container_inline_size`
is its inline half and keeps its old signature. In `DomStyleBindings.cpp`,
`query_container_for_axis` does the same eligibility check on the cascade's own
`Block`, and the condition is evaluated with `block_known = true` and both sizes.
The two readers still share the parser and the `container_condition_*` helpers,
so they cannot disagree about what the prelude says.

## Verification

- **Repro, before → after** (the task file's page, read through
  `getComputedStyle`): `#a` `rgb(0, 0, 0)` → **`rgb(1, 2, 3)`**.
- **The negative that must not change**: an `inline-size` container of the same
  500×500 size still does not answer `@container (min-height: 100px)` — that
  stays `rgb(0, 0, 0)`. Neither does `not (min-height: 9000px)` there, nor
  `(min-width: 400px) or (min-height: 100px)`.
- **test262 is unmoved**: container queries are CSS, not ECMAScript, so the
  subset this engine runs does not reach them.
- **The reftest ledger is unmoved by this change**, measured both ways rather
  than assumed. On the tree this was written against — `main` at `d0c8f7a`, before
  Phase 942 landed — `make reftests` gave **357 agree, 145 disagree of 502 pairs**
  and "ledger: 145 pair(s) recorded, and exactly those this run", the same on the
  build before this phase and the build after it. On the merged tree, with
  Phase 942's two background-clip inherit pairs in it, the same run gives
  **359 agree, 143 disagree**, again matching the ledger exactly: the gain is
  Phase 942's and this phase moves neither number.
- **Unit suites:** new `tests/suites/951-a-block-size-container-feature.cpp`
  (22 cases: the repro, both sides of min/max, `min-block-size`,
  `max-block-size`, the range forms, `height = 400px`, a chained range, the
  inline-size container refusing the axis, `not` of a block feature there, a
  size container with no declared height, both axes in one condition, a named
  container, the `container` shorthand, and a nearer inline-size container that
  does not hide the `size` container behind it). It is **red on the build before
  the change** — 12 of the 22 cases fail, in both readers — and green after.
  `make -j2 test`: all 901 suites pass; 114/114 cross-origin checks.
- `make -j2 asan-suite SUITE=tests/suites/951-a-block-size-container-feature.cpp`:
  passes alone, no ASan or UBSan findings.

## Still open

- **The block size is the declared one, not the laid-out one.** A container
  whose height comes from its content — no `height`, a documented 500px box built
  from padding and children — has no block size here, so a block-axis feature
  against it is unknown. That is an honest unknown rather than a wrong answer,
  and it is what the second half of the task file's note asks for; wiring the
  box tree's heights into the cascade is a larger change than this row.
- **`aspect-ratio` and `orientation`** remain features this engine does not have
  (`container_feature_from_text` returns them as unknown), unchanged here.
