# UAX #29's sentence boundaries, by Unicode's own cases

Two files, gzipped here byte for byte as the Unicode Consortium publishes them:

| File | Cases | What it is |
| :--- | ---: | :--- |
| `SentenceBreakProperty.txt.gz` | 2,930 ranges | Each code point's `Sentence_Break` class: `CR`, `LF`, `Extend`, `Sep`, `Format`, `Sp`, `Lower`, `Upper`, `OLetter`, `Numeric`, `ATerm`, `STerm`, `Close`, `SContinue`, and `Other` for everything else. `tools/gen_sentence_break_tables.py` reads it and writes `include/litebird/render/SentenceBreakTables.hpp`. |
| `SentenceBreakTest.txt.gz` | 512 | Code points with a `÷` where a sentence starts and a `×` where none does, the comment on each line naming the rule that decided it. `make sentence-conformance` runs the engine's rules over all 512. |

Both are `SentenceBreakProperty-17.0.0.txt` / `SentenceBreakTest-17.0.0.txt`,
from `unicode-org/unicodetools` at commit `243a758f24ad` (28 December 2026),
path `unicodetools/data/ucd/17.0.0/auxiliary/`:

    https://github.com/unicode-org/unicodetools/blob/243a758f24ad/unicodetools/data/ucd/17.0.0/auxiliary/SentenceBreakProperty.txt

    https://github.com/unicode-org/unicodetools/blob/243a758f24ad/unicodetools/data/ucd/17.0.0/auxiliary/SentenceBreakTest.txt

The same files are published in the Unicode Character Database with the same
names. The condition of use is Unicode's:
<https://www.unicode.org/terms_of_use.html>.

Why the property file is transcribed here while the word table next door is
probed out of Node: `Extend` and `Format` are invisible to a boundary (rule
SB5), so "did a break happen?" cannot tell `U+0301` from `U+0000`, and the
classes that only SB8 to SB11 distinguish are the ones the rules lean on
hardest. A published property is the right source for a property; the *rules*
are what gets measured, against `SentenceBreakTest.txt` here and against Node's
ICU in `tools/conformance/verify_intl_segmenter.py`.
