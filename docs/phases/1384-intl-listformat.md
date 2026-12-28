# Phase 1384: `Intl.ListFormat`

ROADMAP.md Wave 2 row 10;
[task: the rest of `Intl`](../tasks/1311-the-rest-of-intl.md);
[finding 1384](../findings/1384-intl-listformat.md).

## What was wrong

`Intl.ListFormat` did not exist. `Intl` exposed `NumberFormat`, `DateTimeFormat`,
and `getCanonicalLocales`, so any script constructing `new Intl.ListFormat(...)`
threw `TypeError: Intl.ListFormat is not a constructor`.

## What changed

- `include/litebird/js/JsOps.hpp`: added `intl_listformat_proto` on
  `JsIntrinsics` beside `intl_numberformat_proto` so cross-realm
  `Reflect.construct(Intl.ListFormat, args, newTarget)` resolves
  `newTarget`'s realm `%ListFormatPrototype%` when `newTarget.prototype` is not
  an object (ECMA-402 §14.1.1 / `GetPrototypeFromConstructor`).
- `src/js/BuiltinsIntl.cpp`: implemented ECMA-402 §14 `Intl.ListFormat` over
  the four locale patterns (`en-US`, `en-GB`, `fr-FR`, `de-DE`):
  - Enforces `requires 'new'`, reads `newTarget.prototype` before
    `CanonicalizeLocaleList(locales)` and `GetOptionsObject(options)`
    (`localeMatcher` -> `type` -> `style`), and roots `JsValue` handles via a
    `Heap::add_root_provider` scope across user getters and element conversion.
  - Supports `type` (`"conjunction"`, `"disjunction"`, `"unit"`), `style`
    (`"long"`, `"short"`, `"narrow"`), `resolvedOptions()`, `format(list)`,
    `formatToParts(list)`, and `Intl.ListFormat.supportedLocalesOf(locales,
    options)` (`ToObject(options)` per §9.2.9, extension-stripping language tag
    lookup, and `en-GB-u-...` preservation).
  - Iterates lists via `js_iterate` (`StringListFromIterable`), throwing
    `TypeError` and closing active iterators on non-string elements or sparse
    holes without calling `return()` when `next()` itself throws.
  - Emits `{ type, value }` array elements in `formatToParts`, skipping empty
    element strings and merging adjacent `"literal"` parts while treating
    `{0}`/`{1}` text inside element strings strictly as literal data.
- `tests/suites/1384-intl-listformat.cpp`: unit tests covering descriptors,
  constructor evaluation order, subclassing, cross-realm fallback, locale/option
  validation, all 36 locale × type × style pattern combinations, `formatToParts`
  empty-element merging, iterator closing, brand checks, and
  `supportedLocalesOf`.

## Verification

- Differential check against **Node v22.22.3** (ICU with CLDR data): **2,174 /
  2,208** identical byte-for-byte; the 34 differences are `resolvedOptions().locale`
  normalization (`fr-CA` -> `fr-FR`, `de-AT` -> `de-DE`, `en` -> `en-US`), matching
  `NumberFormat` and `DateTimeFormat`.
- `tc39/test262` (`2e58f87d8350`) `intl402/ListFormat`: **76 / 81** pass (remaining
  5 test `es-ES` and bare `"en"` locale string preservation outside this engine's
  four-locale table).
- `make -j2 test` (**1,203 / 1,203** engine suites + **114 / 114** cross-origin checks),
  `make js-conformance` (**1,201 / 1,203**), `make dom-conformance` (**678 / 678**),
  `make url-conformance` (**1,188 / 1,188**), `make verify-bytecode` (**968 / 968**),
  `make test262-runner-self-test` (**14 / 14**), `make wpt` (**10,128 / 10,384**).
- `make -j1 asan-suite SUITE=tests/suites/1384-intl-listformat.cpp`, ASan+UBSan
  runs of `1311`/`1321`/`1354`/`1384`, and ASan GC stress across getters/iterators
  and 23,999 `formatToParts` entries.
- `python3 tools/ci/check_suites.py --base origin/main`,
  `python3 tools/ci/check_docs.py --base origin/main`,
  `python3 tools/ci/check_rows.py`, and `python3 tools/ci/check_numbers.py`.

## Still open

The rest of [`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md)
(`Collator`, `PluralRules`, `RelativeTimeFormat`, `DisplayNames`, `Segmenter`,
`DurationFormat`, remaining `NumberFormat`/`DateTimeFormat` options, and
fifth-locale data).
