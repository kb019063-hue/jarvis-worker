# `matchMedia` and a sheet's `media` attribute drop `not`, and an unknown media type or feature matches

**Done in Phase 870**
([phase](docs/phases/870-matchmedia-and-a-sheets-media-take-the-parsers-answer.md),
[finding](docs/findings/870-the-unknown-feature-is-not-negatable.md)),
measured first: the one evaluator is now the parser's — it parses the query
list and asks `MediaQuery::matches`, so `not` negates its query, an unknown
type is false and negated true, an unknown or malformed feature makes the
whole query false even under `not`, one `not`/`only` prefix is allowed, and
the comma list is any-of. Both `matchMedia` and a sheet's `media` follow it;
the parser's `@media` rules and what is painted were already right. The
measurement's tables stand below as they were taken.
Measured on 6 December 2026 by the landing session on `main` at `e145cf2`
(the same with #864), against jsdom 31.0.0, a screen 800 px wide:

| the query | `matchMedia(q).matches` here | by the standard |
| :--- | :--- | :--- |
| `not all` | `true` | `false` |
| `not screen` | `true` | `false` |
| `not print` | `false` | `true` |
| `bogus` | `true` | `false` |
| `screen and (bogus-feature)` | `true` | `false` |
| `only screen`, `all and (max-width: 10px)` | `true`, `false` | the same |
| `not all and (max-width: 10px)` | `false` | `true` |

And a sheet under each as its `media` attribute, one rule that colours a
`div`:

| `<style media="…">` | `getComputedStyle` here | painted here | jsdom |
| :--- | :--- | :--- | :--- |
| `not all`, `not screen`, `bogus` | applied | not applied | not applied |
| `not print`, `not all and (max-width: 10px)` | not applied | applied | applied |
| `screen and (bogus-feature)` | applied | applied | not applied |
| `only screen` | applied | applied | applied |
| `all and (max-width: 10px)` | not applied | not applied | not applied |

`@media not all`, `@media not screen`, `@media not print` and `@media bogus`
inside a sheet are right in both. Before Phase 857 a sheet applied unless its
attribute had the letters `print` in it, so six of these eight were wrong
then too (`all and (max-width: 10px)` among them, which Phase 857 mended);
`not all and (max-width: 10px)` was right by accident and is wrong since.

How it was seen:

```
build/litebird --run-js 'console.log(matchMedia("not all").matches, matchMedia("not print").matches, matchMedia("bogus").matches)'    # true false true; the standard: false true false
```

## Files

`src/js/DomBindings.cpp` (`evaluate_media_query`: `not`, `only`, an unknown
type, an unknown or malformed feature, each as Media Queries 4 §3 has it; the
parser's own evaluation of `@media` is right and could be the one), a suite
of its own, `tools/computed/rules.py` (a `not` and an unknown type among the
attributes it asks).

## Described in

Media Queries 4 §2.1 (`not`, `only`), §3 (an unknown type or feature makes
the query false); CSSOM View (`matchMedia`); Phase 857.
