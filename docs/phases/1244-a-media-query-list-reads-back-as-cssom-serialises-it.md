# Phase 1244 — a media query list reads back as CSSOM serialises it

Task row 132 (`docs/tasks/868-matchmedia-and-a-sheets-media-drop-not.md`), the
one item Phase 949 left open in it: "the canonical `MediaList` serialisation
and the empty-alternative reads". Found by the landing session's differential
on 6 December 2026 and left there when the evaluator was mended.

## What was wrong

Three readers of one list disagreed with Chromium 158.0.8127.0, each in its
own way:

- `window.matchMedia(q).media` answered `q` as it was typed — `SCREEN` stayed
  `SCREEN`, `  screen  ` kept its spaces, and `screen or print`, which the
  grammar does not take, read back as a query that could be asked again.
- A `MediaList` — a sheet's `media`, a `@media` rule's list, an `@import`'s —
  serialised each alternative (Phase 864: lowercased, whitespace collapsed,
  `feature: value`) but **dropped** the empty alternatives: `screen,,print`
  read `screen, print` where Chromium has `screen, not all, print`, and `,`
  read as the empty list where Chromium has two `not all`s.
- A `@media` rule's `cssText` wrote its prelude as it was typed:
  `@media SCREEN and (MIN-WIDTH:100px)`, where Chromium writes
  `@media screen and (min-width: 100px)`.

The grammar was already in the engine: `evaluate_media_query` answers whether
a list matches, and Phase 949 taught it that a query which does not parse is
`not all`. What was missing was the same grammar asked for the *text*.

## What changed

`src/js/DomBindings.cpp`, beside the evaluator and asking the same grammar:
`serialize_media_query_list` and `serialize_media_query_list_items` (declared
in `include/litebird/js/DomBindings.hpp`).

- The list is split on the commas at the top level, **keeping** an empty
  alternative; a list that is empty or all whitespace is no list at all
  (`mediaText = ''` and `' '` read `''` with a length of 0).
- One alternative is tokenised into words and groups (a group's text is what
  stood between its parentheses, and a `)` nothing opened makes the query
  invalid), and the token stream is held to the grammar: a type with an
  optional `not`/`only` and then `and <term>`s; or a condition, which is `not`
  and a group, or a group and then `and`/`or` and groups. A query that does not
  parse serialises `not all`.
- A query that does parse serialises canonically: lowercased, one space where
  whitespace stood, a feature's colon written `feature: value`, a media type of
  `all` left out when a condition follows it (`all and (min-width: 1px)` is
  `(min-width: 1px)`), and a group the text left open closed where the text
  ends (`((width)` is `((width))`; `screen and (min-width: 100px` is
  `screen and (min-width: 100px)`).
- A group's *content* is read the same way, recursively, so a condition's
  nested features are spaced too: `((min-width:100px) and (max-width:900px))`
  is `((min-width: 100px) and (max-width: 900px))`, and `(not (color:8))` is
  `(not (color: 8))`. A CSS comment is whitespace wherever it stands, and one
  the text ends inside is whitespace to the end (`(color) /* c` is `(color)`;
  a list that is only a comment is the empty list).
- A group holding something that is not a feature this engine knows is
  Chromium's `<general-enclosed>`: it reads back **as the text it was written
  as** — `(bogus)`, `(bogus-feature: 1)`, `(foo:"a:b")`, `( foo : "a:b" )`,
  `((min-width:100px)and(max-width:900px))` — and the query around it matches
  nothing. `and(` with no space before the parenthesis is one *function* token
  and not the keyword, so `(min-width:100px)and(max-width:900px)` is no query
  at all and reads `not all`.
- `serialize_media_query_list_items` is what `MediaList.length`, `item(i)` and
  the indexed reads count, so the list's items and its text cannot disagree.
- `MediaListState`'s items, its `mediaText`/`toString`, the `@media` rule's
  prelude in `cssText`, `appendMedium`/`deleteMedium` and
  `matchMedia(q).media` all ask it. `matchMedia` still *matches* the text the
  page asked (`evaluate_media_query(asked)`) and only *reports* the
  serialisation — a canonical `not all` matches what its raw form did.
- `appendMedium`/`deleteMedium` take one medium and not a list: Chromium
  appends nothing for `screen, print` (no error) and throws `NotFoundError` to
  delete one, and so does this now. A medium that does not parse appends
  `not all`, as Chromium does.

The old `serialise_media_query` in `DomStyleBindings.cpp` is gone; the splitter
`media_alternatives`, which the *evaluator* uses and which is right for it
(an empty alternative cannot match), stays.

## Verified

- The reference browser, 132 cases asked of both engines (96 of
  `matchMedia(q).media`, 20 of a `<style>` element's `sheet.media` — text,
  length, items and the attribute beside it — 6 of a `@media` rule, 10 of
  `appendMedium`/`deleteMedium`, and the round trip of a `mediaText` write):
  `main` disagrees with Chromium 158 on **every** `matchMedia(...).media` that
  is not already canonical, and here **131 of the 132 cases agree**, with one
  case (2 answers) left: an `@media` rule whose query ends inside a group is
  kept here and dropped by Chromium (§5). The harness is
  `build/reference/media.cjs`, which runs a script in the reference browser;
  the same script runs here through `--run-script`.
- `tests/suites/1244-a-media-query-list-reads-back-as-cssom-serialises-it.cpp`
  pins the 132 answers, the eight comment cases and the `<general-enclosed>`
  ones among them. On `main` it fails on its first line
  (`matchMedia('SCREEN').media` is `SCREEN` there).
- `make test` → `All 1106 engine test suites passed successfully!` (after
  `main` was merged in for the conflict with #1241); `make asan-suite` on the
  new suite → passed.
- `python3 tools/reference/diff_reference.py --binary build/litebird` →
  `36 pages measured, 321 boxes graded: 36 pages agree with Chromium, 0 boxes
  disagree`.
- `make reftests` → `502 pairs ... 366 agree, 136 disagree`, the same two
  numbers as `main`'s build, and the same 40 failing pairs named: nothing a
  script reads here is anything that is painted differently.

## Still open

- An `@media` rule whose query ends inside a group — `@media screen and
  (min-width: 100px { p { color: red } }` — is a rule here and **no rule at
  all** in Chromium 158, which refuses the prelude at the `{`: `cssRules.length`
  is 1 here and 0 there. Its list now reads `not all`, so it cannot apply and
  only its existence differs. The refusal belongs to the CSS parser
  (`CssParser` for the cascade, and the rule parser behind `cssRules`), which
  is a row of its own: what is open is the parse of an at-rule's prelude and
  not this list's text.
- A CSS comment in the *stylesheet*'s `@media` prelude: the list the rule
  reads back through is now comment-free (`(color) /* c */` is `(color)`, as in
  Chromium), but what the CSS parser hands that list is its own business and no
  case asked a rule's prelude with a comment in it.
