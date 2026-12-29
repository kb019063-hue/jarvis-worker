# The boundary is not the word

Finding 1551, of [phase 1551](1551-intl-segmenter-segments-words.md).

UAX #29 defines *possible* word boundaries, not words. Its rules join letters
to letters and numbers to numbers across a small set of "between two of the
same" punctuation — `can't`, `3.14`, `A.B.C` — and then stop: every other
position is a boundary. What an implementation does next is called dictionary
segmentation, and ICU does it for scripts that do not space their words: Han,
Hiragana, Hangul, Thai, Lao, Khmer, Burmese and Japanese kana runs.

The engine now does the first half and not the second, and the phase says so
in the same words:

| text | Node (ICU) | this engine |
| --- | --- | --- |
| `日本語のテキスト` | `日本語` `の` `テキスト` | `日` `本` `語` `の` `テキスト` |
| `한국어` | `한국어` | `한` `국` `어` |
| `カタカナ・テスト` | `カタカナ` `・` `テスト` | the same |
| `ไทย` | `ไทย` | `ไทย` |

The last two rows are the interesting ones. Katakana is a `Word_Break` class of
its own, so a katakana run is a word without any dictionary, and Thai happens
to be one dictionary word here. That is what makes the difference a *data*
gap rather than an algorithm gap: the rules are right, and a script with no
spaces needs entries the engine does not have.

Two more things a later phase should know.

**The classes had to be probed, not read.** A `Word_Break` table is 2,321
ranges and the temptation is to type it in from `WordBreakProperty.txt`. The
fingerprint method the grapheme table used (`tools/gen_terminal_grapheme_tables.py`)
transfers, but only with two probes more than the obvious ones: letters and
numbers join each other in both directions (WB9, WB10), so `c + ",1"` and
`c + ":a"` are what tell them apart, and a regional indicator needs `RI + c`
because no other character pairs with it. Without that last probe, an Other
character fingerprints exactly like an indicator and every `!` in the language
became a flag.

**`isWordLike` is not the classes either.** `_` is an `ExtendNumLet` and
therefore part of a word, and it is not word-like on its own; `²` is part of
nothing but is not word-like either; a Han character is not a word by the
rules and *is* word-like. ICU's question turns out to be the Unicode property
one — Alphabetic or a decimal digit — and the engine had those tables already,
from the regexp property escapes. The word classes say where boundaries are;
they do not say what a word is.
