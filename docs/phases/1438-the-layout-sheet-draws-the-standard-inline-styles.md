# Phase 1438 — the layout sheet draws the standard inline styles

Task 873, step 4 only. Step 5 (`hr`) remains the completed work of Phase 1399.

## What was wrong

The script-facing HTML defaults already gave `u` and `ins` underlines, `s` and
`del` line-throughs, `mark` a yellow background and black text, and links the
standard blue. Layout reads a separate user-agent sheet: it drew none of the
text decorations or the mark background, colored linked anchors `#0066cc`,
and gave `code` an engine-only `#f1f5f9` background. Since the painter already
supports those lines and inline backgrounds, the mismatch was in the layout
sheet's rules.

## Change

`StyleResolver::default_user_agent_stylesheet()` now carries the standard
inline presentation: `u, ins` underline, `s, del` use line-through, `mark` has
a yellow background and black text, and `a[href]` is underlined in `#0000ee`.
The old `code` background rule is removed; `code` remains inline and
monospaced. The DOM-side defaults and the painter did not need changes.

The focused suite `tests/suites/1438-inline-elements-use-the-standard-user-agent-styles.cpp`
checks the used styles and the display list: four red semantic lines, the link's
blue underline, the mark's yellow band and black text, an anchor without `href`
remaining unstyled, and `code` having a transparent background.

## Verification

- `make -j2 suite SUITE=tests/suites/1438-inline-elements-use-the-standard-user-agent-styles.cpp`:
  **1/1** suite passed.

## Still open

No remaining step of Task 873. The separate `center` and `q` discrepancies in
the task's initial measurement are outside this task.
