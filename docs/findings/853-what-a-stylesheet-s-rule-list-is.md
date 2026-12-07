# Finding 853 — what a stylesheet's rule list is, to three implementations

Status: **open**. The lane is Phase 853's
(`docs/phases/853-a-stylesheet-s-rule-list-inserted-and-deleted.md`): 200 generated
pages, each with one `<style>` of one to three rules, read back as
`document.styleSheets`, `cssRules`, each rule's `cssText`, `selectorText`, `style`,
`type`, index and parent, then written to once with `insertRule` or `deleteRule`,
then handed nine rules a sheet cannot take. **6,370 answers graded, 0 excluded,
1,119 disagree.** Six causes, and the first three are new kinds of defect for this
repository's differentials.

The two references agreeing on every graded answer is the headline of the lane
rather than an aside: the object model of a stylesheet — the live list, object
identity, the index an insert returns, what a delete leaves, the error names — is
specified tightly enough that jsdom 31.0.0's CSSOM and Chromium 158.0.0's agree on
all of it, so every one of these 1,119 answers is a real difference and not a
disagreement about taste.

## The causes

1. **`CSSStyleSheet.media` is not there** — 200 answers. Both references give a
  `MediaList` always present on a sheet (`.media.mediaText` is `''` for a `<style>`
  with no `media` attribute); this engine's sheet has no `media` property at all, so
  `String(sheet.media && sheet.media.mediaText)` is `undefined`. CSSOM §6.4.1: the
  attribute exists on every sheet, and a sheet whose text is a `media` list the
  document wrote reads it back.
2. **`insertRule` refuses a rule both references take** — 400 answers, two shapes.
  `p { color: red` with the block left open is a rule to both references (CSS Syntax
  3 §5.4 ends a block at EOF) and a `SyntaxError` here. `@media { p { color: red } }`
  — an empty media query list, which CSS Media Queries 4 §3 reads as *all* — is a
  rule to both and a `SyntaxError` here. This is the engine being *stricter* than
  the two references, which the earlier lanes never saw: their defects were all the
  engine accepting what should be refused.
3. **A misplaced `@import` throws the wrong error** — 200 answers.
  `insertRule('@import "x.css";', sheet.cssRules.length)` throws in all three
  implementations, and all three are right to: an `@import` may only precede the
  other rules. But that is not a syntax error — the rule parses — and CSSOM §6.4.2
  says the insertion is refused with a **`HierarchyRequestError`**, which is what
  both references throw. This engine throws `SyntaxError`, so a page that catches
  one name and not the other behaves differently here.
4. **The list the refused rules would have joined** — 200 answers, and a
  consequence rather than a separate defect: two rules the references accepted and
  this engine refused leave the list two shorter, so `cssRules.length` after nine
  bad inserts is 2 here and 4 there. It is counted separately because it is the
  visible half of cause 2 for any script that reads the length rather than the
  exception, and it will go with cause 2.
5. **A group rule's `cssText` is laid out on one line** — 66 answers. Both
  references serialise a group rule's block over lines, indented two spaces:
  `@media print {\n  p { color: red; }\n}`, and an empty one `@media print {\n}`.
  This engine writes `@media print { p { color: red; } }` inline, and an empty one
  `@media print {  }` — two spaces and no lines. CSSOM §6.4.3 defines the block's
  serialisation, and the line breaks are part of it because a sheet's text is what
  a page can write back.
6. **An empty declaration block serialises with two spaces** — 39 answers.
  `div { }` — a style rule with nothing in it — is `div { }` to both references and
  `div {  }` here. One space is the separator; two is this engine writing the block
  open, the (empty) declaration list, and the close with its own separators.
7. **An attribute selector keeps the source's quotes** — 14 answers.
  `[data-x='1']` reads back `[data-x="1"]` in both references — CSSOM §6.4.6
  serialises an attribute selector's value as a double-quoted string — and as
  `[data-x='1']` here. It is the same defect Phase 847 recorded one layer down for
  `content: 'x'` (cause 2 there) and Phase 814 recorded for `quotes`: the source
  text is kept where a serialisation is owed.

## What the ledger's 1,119 lines are

One line per `(case, subject, question)`. Three quarters of it is three questions —
`sheet.media` (200), the two refusals (400) and the error name (200) — asked once
per case because they do not depend on the sheet's text at all. The rest is spread
over the serialisation causes, which is why a fix to any one of them will take a
large, contiguous block of lines out at once: fixing `insertRule`'s two refusals
takes 600 lines, and fixing the group-rule layout takes 66.

The corpus is pinned to 200 cases at seed 1, and the two references exclude
nothing, so there is no "the references disagree, so this is not graded" column in
this lane: every line is a defect by construction.
