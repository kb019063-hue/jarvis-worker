# Phase 1070: a paragraph's top margin is its own em

`p { margin: 8px 0 }` in `StyleResolver::default_user_agent_stylesheet` where
the HTML standard's Rendering section says `margin-block: 1em`. At the default
text size that is `8px` against `16px`, and because a paragraph's top margin
collapses up through `body` and `html`, the whole page sat 8px too high:

    <body style="margin:0"><p>ordinary text</p></body>

Chromium puts the paragraph's border box at `y=16`; this engine put it at `y=8`.
With `body{margin:8px}` it was the same 8 against 16. Every box after the
paragraph moved by that difference.

This is the first of the three follow-ups
`docs/tasks/759-absolutely-positioned-boxes-ignore-their-static-position.md`
left after Phase 774, named there in as many words. The row also says the repro
is "still 15px out"; measured, it was 8px, because the surrounding page has
changed since the row was written. Measuring before trusting a row's arithmetic
is the habit Phase 774's own finding records.

The other two follow-ups remain free: an absolutely positioned box with
`width:auto` that does not shrink to fit, and an out-of-flow box inside an inline
formatting context (row 3, which is #1041's).

## Verification

`tests/suites/1070-a-paragraphs-top-margin-is-its-own-em.cpp` — four assertions,
**red on `main` at the last one** and green with the change. Every expected value
is Chromium 158's, measured through `tools/watch/chrome.sh`:

| case | Chromium | before | now |
|---|---|---|---|
| `p` margin, 16px text | `16px` | `8px` | `16px` |
| `p` margin, in a `font-size:20px` block | `20px` | `8px` | `20px` |
| `p` margin, in a `font-size:10px` block | `10px` | `8px` | `10px` |
| `body{margin:0}`, first paragraph's box | `0 16` | `0 8` | `0 16` |

`1em` is not a hardcoded replacement for `8px`: it resolves against each
paragraph's **own** font size, which is what an em in a UA sheet means and what
the three margin rows pin.

The rest of that sheet was measured at the same time and is already right —
`h1` `21.44px/32px`, `h2` `19.92px/24px`, `h3` `18.72px/18.72px`, `h4`
`21.28px/16px`, and `dialog p { margin: 16px 0 }` all match Chromium 158 exactly,
so none of them is touched.

Nothing else moved: `make test` **974/974** and 114/114; `make reference-diff`
35 pages / 308 boxes / 0 disagree; `make reftests` **362 agree, 140 disagree**,
which is the baseline `main` gives with this change reverted.

## Files

- `src/css/StyleResolver.cpp`: the `p` rule in `default_user_agent_stylesheet`.
- `tests/suites/1070-a-paragraphs-top-margin-is-its-own-em.cpp`.
