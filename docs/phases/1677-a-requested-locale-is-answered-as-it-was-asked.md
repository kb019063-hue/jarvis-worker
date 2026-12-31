# A requested locale is answered as it was asked

Phase 1677. `resolvedOptions().locale` is the one `Intl` answer a page reads
without using the object: a feature test, a language picker's current value, a
stored preference being echoed back. It was answering two different things,
neither of them what Node v22.22.3 answers.

Two resolvers stood in `src/js/BuiltinsIntl.cpp`:

- `resolve_locale`, used by `NumberFormat`, `DateTimeFormat`, `PluralRules`,
  `Segmenter`, `ListFormat` and `DisplayNames`, tried the exact tag, then
  **substituted the language's default region**, then fell back to `en-US`;
- `collator_locale_for` kept the requested tag and dropped a region it did not
  carry.

Measured over seven objects and twelve requested locales, that gave three
answers: `new Intl.NumberFormat('en')` said `en-US`, `'de'` said `de-DE`, and
`'en-ZZ'` said `en-US`, where Node says `en`, `de` and `en`.

## What changed

One resolver, ECMA-402 §9.2.3 `BestAvailableLocale`, over the tags this engine
carries — `en`, `en-US`, `en-GB`, `fr`, `fr-FR`, `fr-CA`, `de`, `de-DE`:

1. the requested tag, if it is one of those;
2. else the same tag with subtags cut from the right, until one is;
3. else `en-US`.

`resolve_list_locale` calls it now instead of keeping a second copy, and the
list/display-name pattern tables are read by the **language's** data
(`en` → `en-US`'s patterns, `fr-CA` → `fr-FR`'s) through `locale_data_name`.
`PluralRules` still answers the bare language for a locale a page named — that
is ICU's behaviour and it is why `new Intl.PluralRules('en-GB')` is `en` — but
the fallback question is now asked properly, so `'zz'` is `en-US` where it used
to be `en`.

## Measured

`tests/suites/1677-a-requested-locale-is-answered-as-it-was-asked.cpp`: **84
answers**, seven objects × twelve requested locales, identical to Node v22.22.3
in every row:

```
NumberFormat    en=en en-GB=en-GB de=de de-DE=de-DE fr=fr fr-FR=fr-FR fr-CA=fr-CA undefined=en-US zz=en-US en-ZZ=en EN=en en-us=en-US
Collator        en=en en-GB=en de=de de-DE=de fr=fr fr-FR=fr fr-CA=fr-CA undefined=en-US zz=en-US en-ZZ=en EN=en en-us=en-US
PluralRules     en=en en-GB=en de=de de-DE=de fr=fr fr-FR=fr fr-CA=fr undefined=en-US zz=en-US en-ZZ=en EN=en en-us=en
```

`Collator` and `PluralRules` keep their own condensing (it is ICU's, and the
rows say so); what moved is the truncation and the fallback.

## What it costs, and the one thing written to

Three suites had rows that recorded the old answers —
`tests/suites/1311-intl-numberformat.cpp`, `1384-intl-listformat.cpp` twice —
and each now says why it moved.

`fr-CA` is the one row that is written rather than deduced: Node carries
Canadian French patterns and this engine does not, so the tag is answered as
itself and formatted from `fr-FR`'s data. A page that asks
`new Intl.NumberFormat('fr-CA').resolvedOptions().locale` gets `fr-CA` and one
that formats `1234.5` gets `fr-FR`'s grouping, which differs from ICU's in the
group separator. That divergence is [finding 1677](1677-the-tag-was-answered-and-the-data-was-not.md).
