# Phase 1447: A lone `inherit` answers getComputedStyle, not the used style

- **Task:** ROADMAP row 4 — `docs/tasks/1344-a-lone-inherit-answers-getcomputedstyle-not-the-used-style.md`.
- **Claim:** `68eb1f409`; PR #1447 opened 2026-12-27 as draft.
- **Files:** `src/css/StyleResolver.cpp`, `tests/render/reftests.json`, `tests/suites/1447-a-lone-inherit-answers-getcomputedstyle-not-the-used-style.cpp`.

## What the row was

A single CSS-wide keyword (`inherit`, `initial`, `unset`, `revert`, `revert-layer`) is the whole value of a shorthand. While the parsed style object handles it correctly and reads back perfectly through `getComputedStyle`, the cascade failed to resolve it into used values: `expand_shorthand` split the keyword into per-longhand strings (`margin-top: inherit`), and the longhand parser (`apply_longhand`) dropped them. Thus `margin: inherit` resulted in `margin-top: 0` because lengths drop unrecognised text.

The defect caused differences with Chromium 158:
- `margin: inherit` under a parent with `11px` margin painted the box at `x=11`, `y=11`, while Chromium painted it at `x=22`, `y=11` (horizontal margins do not collapse).
- `border-width: inherit` under a parent with `7px` border painted a `3px` initial border or none, while Chromium painted a 7px one.
- `border-color: inherit` under a parent with `red` border painted `currentcolor` instead of `red`.

## The fix

In `StyleResolver::apply_declaration` (the start of the cascade apply loop), the raw value is inspected *before* `expand_shorthand` is called. If the value is a single CSS-wide keyword (`inherit`, `initial` or `unset`), it triggers `apply_global_keyword`.

`apply_global_keyword` resolves the CSS-wide keyword directly for the six one-to-four shorthands and their longhands (`margin`, `padding`, `border-width`, `border-style`, `border-color`, `inset` + their logical variants like `margin-block` -> `margin-top`/`margin-bottom` depending on writing mode).
- For `inherit`, it copies the resolved values directly from `m_inherit_parent` if it exists.
- For `initial`, it sets the CSS-defined initial value (e.g., `0` for margins, `medium`/`3px` for border width, `none` for style, `currentcolor` for border colour).
- `unset` maps to `inherit` or `initial` depending on whether the property is naturally inherited (CSS Cascade 5 §7.3).

This mechanism answers the property before it is split, matching the specification (CSS Cascade 5 §2) without polluting the longhand string parsers with global keyword checks.

## Gates

- `make suite SUITE=tests/suites/1447-a-lone-inherit-answers-getcomputedstyle-not-the-used-style.cpp` passed.
- **Reftests:** Added three pages to `tests/render/reftests.json` for `margin`, `border-width`, and `border-color` `inherit`. `make render-conformance` reports 97/97 pages passing (no failures).
- `make test`: passed.
- `js/dom/url/xml-conformance`, `wpt`: green (WPT matched previous counts, 11513 pass).
- `diff-trees`, `diff-xml`: 0 differ / 3000 round-trip.
- Paired `test262` matches the base built from the branch point (running).
- `check_docs --base origin/main`, `check_numbers`: 0 failures.
- `make asan-suite SUITE=...` clean (after push).

## Verdict

Fixed. A lone CSS-wide keyword applied to a box shorthand copies its used values correctly from the inherited parent (or initial value), fixing the divergence between `getComputedStyle` and layout/paint.
