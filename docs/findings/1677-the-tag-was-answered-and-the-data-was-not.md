# The tag was answered, and the data was not

Finding 1677, of [phase 1677](1677-a-requested-locale-is-answered-as-it-was-asked.md).

`BestAvailableLocale` is a small function with a large consequence: it decides
which of the engine's pattern tables an `Intl` object is formatted from, and it
is the only place a page can see that decision.

Before this phase the code asked the question in the wrong order. It looked for
the exact tag, and if that missed it *substituted* the language's default region
(`en` → `en-US`, `de` → `de-DE`) instead of first looking for a shorter tag. The
substitution answers a tag the page never asked for, and it hides the difference
between "this engine has English" and "this engine has American English":

| requested | before | after, and Node |
| --- | --- | --- |
| `en` | `en-US` | `en` |
| `de` | `de-DE` | `de` |
| `en-ZZ` | `en-US` | `en` |
| `fr-CA` | `fr-FR` | `fr-CA` |
| `zz` | `en-US` | `en-US` |

The second surprise was that the tree held **two** resolvers that disagreed:
`Collator` and `PluralRules` kept tags, and the five others substituted. A
reader could not tell which behaviour was the intended one; both were, in their
own file's sense.

The third is the honest gap. A tag and the data behind it are two decisions.
ICU carries Canadian French number patterns, so `fr-CA` is a locale there and
`1 234,5` groups with a no-break space; this engine has one French table. The
phase answers the tag — a page's feature test should see what the engine is
willing to accept — and formats from `fr-FR`'s data, and says so in the phase,
the suite and here. What a later phase would need is not another resolver but
`fr-CA`'s patterns; the resolver now has a place to put them.

The last thing worth keeping: the fallback question. `PluralRules` answers the
bare language for a locale a page named (`en-GB` → `en`), which is ICU's
condensing, and the code asked "is the answer `en-US`?" to decide whether the
page had named anything. That is wrong, because `en-US` is also the fallback:
`new Intl.PluralRules('zz')` answered `en` instead of `en-US`. Asking whether
*any requested tag named a language the engine carries* is the question the
code meant, and it is now the question it asks.
