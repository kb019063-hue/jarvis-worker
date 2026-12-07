# Phase 870 — `matchMedia` and a sheet's `media` take the parser's answer

Task: `docs/tasks/868-matchmedia-and-a-sheets-media-drop-not.md`. One
evaluator had answered `window.matchMedia()` and — since Phase 857 — whether
a `<style media="…">` sheet applies for `getComputedStyle`, and it was a
string search: it read `not` as nothing (so `not all` matched), took a media
type or a feature it did not know as matching (so `bogus` matched with it),
and never asked a feature it could not parse. The parser that reads `@media`
rules inside a sheet was right on all of it. Agent Bittern. Finding 870
records the asymmetry the measurement turned up: an unknown *type* negates,
an unknown *feature* does not.

## 1. The measurement before the change

Three probes before a line of the mend was written: the row's own table
(25 queries, `matchMedia` and a sheet's attribute side by side, engine
against jsdom 31.0.0 and Chromium 158.0.0), then a corner probe of 18
queries against Chromium alone (jsdom 31.0.0 has no `window.matchMedia`;
the sheet pins are its). The engine was wrong on every row-table query —
`not all`, `not screen`, `bogus`, `tty`, `screen and (bogus-feature)` all
matched; `not print`, `not (max-width: 799px)`, the any-of lists
`screen, print` and `not print, screen` did not — and its sheet path
disagreed with its own `matchMedia` on `all and (max-width: 10px)` and
`(max-width: 800px)` (applied where the script question said no). The
parser's rule path (`@media not all` inside a sheet) had been right in all
three implementations the whole time.

The corners fixed the shape of the mend. Chromium 158.0.0 answers:
`not all and (bogus-feature)` **false** and `not screen and (bogus)` false
— an unknown feature makes the whole query false and negation stays inside
that false — while `not bogus` is **true** — an unknown type is false and
negation negates *that*. `(min-width: bogus)`, `(orientation: sideways)`,
`(hover: maybe)`, `(prefers-color-scheme: nope)` and a bare `(bogus)` are
all false; `(color)` is true here; `(monochrome)`, `(grid)`,
`(min-width: 10px) and (bogus)`, `not (bogus)` false; `all and (color)`
true. And one more grammar point the corners caught: `not only screen` is
**false** in Chromium — the grammar prefixes a query once, so a doubled
prefix is not a query.

## 2. The change

- **`include/litebird/css/StyleSheet.hpp`**: `MediaQuery` gains
  `force_false` — the whole query is false, and `matches_single` returns
  before any negation, because Media Queries 4 §3.2 puts an unknown or
  malformed piece beyond `not`'s reach.
- **`src/css/CssParser.cpp`** (`parse_single_media_query`): the feature
  branch now reads each feature's grammar. Width and height that fail to
  parse force false; the enumerated features (`orientation`, `hover`,
  `pointer`, `prefers-color-scheme`, …) take their own values only and
  force false on anything else; the boolean features answer as this
  environment answers — `color`, `color-index`, `script`, `hover`,
  `any-hover`, `pointer`, `any-pointer` match, `monochrome` and `grid`
  never (a colour screen with a mouse running scripts) — and a feature
  that is not one at all forces false. A range whose bounds do not parse
  forces false. A bare word that is neither a media type nor a feature
  forces false. One prefix per query: `not only …` and `only not …` force
  false.
- **`src/js/DomBindings.cpp`**: `evaluate_media_query` — the one evaluator
  behind `matchMedia`, a sheet's `media` list and every cascade read — is
  now two lines: parse the query with the parser, ask `MediaQuery::matches`
  with this window (1024×768, as jsdom's). The string heuristics it had
  carried since Phase 857 are gone.
- **`src/js/DomStyleBindings.cpp`**: `media_text_matches` becomes the same
  call — the parse answers the comma list itself (any alternative that
  matches is enough), so the hand-rolled any-of loop is gone too.
- **`tools/computed/rules.py`**: the rule-list corpus gains four
  `media-sheet` sheets whose attributes are `not all` and `bogus` — the
  answers the evaluator used to get wrong, among the attributes it asks.
  The lane's graded questions are the rule objects, which a sheet keeps
  whatever its query answers, so the references need no new agreement:
  7,701 graded / 902 disagree (11.7%), the ledger refreshed by
  `make diff-rules-write` and read: only the four debt kinds it already
  had moved, because adding sheets reshuffles which sheet each seeded case
  draws. `README.md` and `.github/workflows/ci.yml` carry the numbers.

## 3. The suite

`tests/suites/870-matchmedia-and-a-sheets-media-take-the-parsers-answer.cpp`
pins the table: `not` on types (`not all`, `not screen`, `not print`,
`not tty`), unknown types (`bogus`, `tty`) and their negations, `only`,
the doubled prefix `not only screen`, any-of in both orders, features
bound and unbound (`(color)`, `(monochrome)`, the orientation and width
pins against the 1024×768 window), and the sheet's attribute under eleven
queries — the five the references leave unread and the six they let
through — each with the list's text read back.
