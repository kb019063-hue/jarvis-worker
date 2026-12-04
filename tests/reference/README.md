# `tests/reference/` — the corpus the reference engine reads too

Every page here is laid out twice: by Litebird and by Chromium
(`tools/reference/`, `make reference-diff`). One page is one CSS question asked
in the smallest markup that still has it, and every element that must be graded
carries an `id`, because an `id` is the only way the engine's box dump and the
reference's DOM meet.

| file | what it is |
| :--- | :--- |
| `corpus/*.html` | the pages |
| `pages.json` | per-page tolerance and the reason for it, plus a note in the page author's own defence of it |
| `ledger.json` | what the last run measured: boxes graded, boxes that disagree, worst deviation. Written by `make reference-diff-write`, never typed |

## Writing a page

- **Name every element you want graded.** An element without an `id` is not
  measured, and a run of 28 pages where 4 boxes were graded would say nothing.
- **No text, where the point is not text.** A `div` with a height asks about
  CSS; a paragraph also asks about the face's advances, and the two answers
  need different tolerances. `text-wrap` and `inline-block-baseline` are the two
  pages that do depend on glyphs, and each says so in `pages.json` with the
  slack it needs and why.
- **Say `padding: 0` where you mean the box.** The reference's UA sheet carries
  a legacy `td { padding: 1px }`; a table page that does not pin it disagrees
  about a hint nobody standardised.
- **One concern per page.** A page that tests three things reports one
  disagreement and teaches nobody where it came from.
- **A page the reference cannot lay out is refused, not failed.** `sy != 0`, a
  viewport that is not 800×600, a device scale that is not 1: the run prints
  `REFUSED` with the reason and takes the page out of both counts.
- **A bug the run finds and you do not fix stays in the ledger** as a
  disagreement, with a row in `AGENTS.md` if it needs one. Do not widen a
  tolerance to make a red line green — that is how a differential becomes a
  decoration.
