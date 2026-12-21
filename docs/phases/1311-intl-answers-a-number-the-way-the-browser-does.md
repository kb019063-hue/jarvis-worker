# Phase 1311: `Intl` is a name a script knows, and `NumberFormat` formats a number the way the browser does

Row: this phase opens [`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md);
[finding 1311](../findings/1311-intl-was-not-a-name-a-script-knew.md).

## What was wrong

`globalThis.Intl` did not exist. Every call a page makes into it — and a
plain `1234.5.toLocaleString('en-US')`-shaped page is not the only one; the
pattern `new Intl.NumberFormat('en-US').format(n)` is in every dashboard,
price list and date line on the web — was a `TypeError`, so a page that used
it showed nothing where the browser shows `1,234.5`. `Number.prototype
.toLocaleString` existed and answered its own English-shaped text, but the
constructor itself was absent, so nothing could ask for a locale, a currency,
a percent or a grouping decision at all.

## What changed

`src/js/BuiltinsIntl.cpp` (new, installed from
`JsInterpreter::install_*` next to `TextDecoder`) adds:

- `Intl.getCanonicalLocales(locales)` — a bounded
  `CanonicalizeUnicodeLocaleId`: language lowercased, a 4-alpha script
  title-cased, a 2-alpha region uppercased, variants lowercased and
  de-duplicated, extensions and private use carried as text, and the
  standard's `RangeError` for a tag that is not one.
- `Intl.NumberFormat(locales, options)`, constructible with or without `new`,
  with `style: "decimal" | "percent" | "currency"`, `currency`,
  `currencyDisplay: "symbol" | "code"`, `useGrouping`,
  `minimumIntegerDigits`, `minimumFractionDigits`, `maximumFractionDigits`.
- `format` as the standard's **getter**, so `nf.format` answers a fresh bound
  function (a detached `const f = nf.format; f(1)` keeps working) and reading
  it off a stranger throws `TypeError`.
- `resolvedOptions()` and `Intl.NumberFormat.supportedLocalesOf()`.

Four locale patterns are carried, as data a reader can check at a glance:

| locale | group | decimal | currency | percent |
| :--- | :--- | :--- | :--- | :--- |
| `en-US` | `,` | `.` | `$1,234.50` | `12%` |
| `en-GB` | `,` | `.` | `US$1,234.50`, `£1,234.50` | `12%` |
| `fr-FR` | `U+202F` | `,` | `1 234,50 €` | `12 %` (`U+00A0`) |
| `de-DE` | `.` | `,` | `1.234,50 €` | `12 %` (`U+00A0`) |

Rounding is CLDR's `halfExpand`: the digit past the ones kept decides, and a
bare 5 rounds away from zero. The digits it rounds are the **shortest decimal
that reads back as the same `double`**, not the exact binary value — and that
is not a detail. `1.005` is stored a hair *below* 1.005, so `%.2f` and an exact
expansion both answer `1.00`; every browser answers `1.01`, because ICU
formats the number as written. `0.125`, which is exact either way, is `0.13`.
The suite holds both.

## What it was measured with

- `tests/suites/1311-intl-numberformat.cpp`, one suite of ninety-odd
  assertions whose every expected string was read out of **Node v22.22.3**
  (ICU) and written with the four invisible characters escaped.
  `make suite SUITE=intl_numberformat_answers_the_four_locale_patterns`
  **passes**; on the tree before this phase the same suite fails on its first
  assertion, because `Intl` is `undefined` and the read is a `TypeError`.
- `make test` — **1,152 suites, all passed**, this one among them.
- `make conformance` **1,973/1,973**, `make js-conformance`
  **1,154/1,158**, `make dom-conformance` **678/678**, `make
  url-conformance` **1,188/1,188** and `make wpt` **9,570/9,824**: every
  count what it was before this phase, which is the point — a new global
  changes nothing a corpus already grades.
- `python3 tools/ci/check_suites.py` and
  `python3 tools/ci/check_docs.py --base origin/main` — both clean.

The build in the sandbox was `-O0` (a whole engine at `-O2` on two cores does
not finish inside a turn); CI's plain build runs the same suites, and no suite
this phase touches is a timing one.

No scoreboard moved: `Intl` is in no corpus this repository runs (test262's
`intl402` suite is not vendored, and the thirteen directories `make test262`
runs carry no `Intl` case), so the counts in `README.md` are what they were.

## What is still open

The rest of `Intl`, in [`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md).
**That task has no row yet**: `AGENTS.md` is 79,921 of its 80,000 bytes, and a
row and its empty row are 88 — the cap fails a pull request that grows the file
past it, so the row waits for the next phase that takes lines out, as Phase
1192's row waited. The file is the record until then. It says:
`DateTimeFormat`, `Collator`, `PluralRules`, `Segmenter`, `DisplayNames`,
`ListFormat`, `RelativeTimeFormat`, `formatToParts`, `formatRange`, notation,
significant digits, `signDisplay`, locale negotiation beyond an exact language
match, and any CLDR data at all beyond the four patterns above. That is a
project-sized piece of CLDR, and none of it is claimed here.
