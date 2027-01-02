# Phase 1819: a pending shorthand lists its covered longhands

The last item of
[task 1256](../tasks/1256-duplicate-declarations-keep-their-first-index.md),
"Duplicate declarations keep their first collection index": a pending
`margin: var(--x)` was listed as `margin` here rather than its four covered
longhands, including when duplicated. Recorded as
[finding 1819](../findings/1819-only-one-pending-shorthand-was-listed.md).
Phase 1278 ordered concrete entries and Phase 1445 partitioned important
ones; this is the representation gap they left.

This pull request first claimed the escaped-url-token row that #1818, opened
minutes earlier, has; I said so on #1818 and took this one instead under
#1819's number, with a new title and `Task:` line. No file of #1818 was
changed.

## What this phase did

`src/js/DomStyleBindings.cpp`, inside `Block`:

- `pending_shorthand_longhands(entry)` returns the names `length` and
  `item()` give for a declaration whose value holds a `var()`. It keeps
  `transition`'s old five-name answer (Chromium's, in a split), uses the two
  measured enumeration orders for `font-variant` and `text-decoration`, and
  otherwise hands back `inline_shorthands()`' order for the 28 shorthands
  whose listing jsdom 31.0.0 and Chromium 158.0.0 agree on. The seven where
  they split (`border`, `columns`, `font`, `outline`, `transition`,
  `background`, `mask`) return nothing and keep their old answer;
- `listed_count` and `listed_name` now iterate those longhands and skip any
  longhand the block already holds, exactly as the old hard-coded
  `pending_transition` branch did. Nothing else in `Block`, and no other
  engine file, changed.

The store keeps the authored text under the shorthand's name, `cssText`
writes the shorthand, `getPropertyValue` reads it as written and the computed
substitution is untouched: CSS Variables 1 §3.1 keeps a value with a `var()`
until substitution, while CSSOM §6.6.1 lists the longhands a shorthand
covers. This is an index question only.

## How it was verified

**`tests/suites/1819-a-pending-shorthand-lists-its-covered-longhands.cpp`**:
196 answers of Chromium 158.0.0's own output, read through
`tools/watch/chrome.sh` on 3 January 2027 before the change, checked against
jsdom 31.0.0 through the DOM-corpus runner. On `main` 67 of them differ; with
the phase the script answers `ok 196`. Its 204 reads cover all 28 agreed
shorthands (`length`, `item()` names, `cssText`, declared read and priority),
a duplicated pending shorthand at the `cssText` and style-attribute doors, a
longhand before one, an `!important` one, `setProperty`, a closed shorthand,
a plain `var()` longhand, a sheet rule's style and two split-shorthand
controls. Where the references split nothing is pinned; three reads of a
longhand written *after* a pending shorthand are deliberately not cases, and
are now their own row.

```
35-shorthand table: 28 agreed enumerations, 7 splits
    main  6fe8e8b6: 28 of the 28 agreed differ, all 7 splits unchanged
    phase 1819:      0 of the 28 agreed differ, all 7 splits unchanged
204-read trial:     199 agreed, 5 splits
    main differs on 70 agreed reads, phase on 3 (the pre-existing shape)
```

`make diff-style-api` (4,403 answers), `make diff-declarations` (6,017) and
`make diff-vars` (2,981) each stay at 0 disagreements with exact ledgers; the
phase's suite and 23 related unit suites pass; `make -j2 all`,
`python3 tools/ci/check_docs.py`, `check_numbers.py`, `check_suites.py`,
`tools/next_ids.py --self-test` and `tools/docs_relative_links.py --check`
report no failures. `AGENTS.md` keeps one empty row between every two rows,
strikes its finished 1256 row and adds the one new open row directly under
it. `docs/tasks/1256-...md` says what Phase 1819 mended and what is left.

## Not in this phase

- [A longhand written after a pending shorthand](../tasks/1819-a-longhand-written-after-a-pending-shorthand.md):
  `margin: var(--v); margin-top: 1px;` leaves `length` 0 and an empty
  `cssText` here where both references list four longhands. The store a parse
  leaves is wrong there, not the enumeration rule; it is a new row and not
  fixed in passing.
- The seven split shorthands' enumerations, the `!important` ordering splits
  and the grid-only shorthands of `shorthands()`, which this measurement did
  not ask.
