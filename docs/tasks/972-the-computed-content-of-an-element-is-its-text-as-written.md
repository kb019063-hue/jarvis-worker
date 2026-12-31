# The computed `content` of an element is its text as written: a list of strings is not one string, `attr()` is not the attribute's text, `none` is not `normal`; and a `content` that is none is kept

Found by the landing session on 8 December 2026 on the page that tried #961
(the strings of `content`; Sanderling) after it was merged: 70 values of
`content`, each by `setProperty`, in a `style` attribute, in a rule for
`::before` and computed on the element, and 22 other properties that take a
string; in Chromium 158, on `main` before #961 (`161a6a2`) and after
(`0870c98`). 165 of 372 answers were Chromium's before and 302 after, none
lost. What is left of `content`:

| `content`, on an element | here | Chromium 158 |
| :--- | :--- | :--- |
| `"a" "b"`, computed | `"a" "b"` | `"ab"` |
| `"a" attr(x)`, computed (no such attribute) | `"a" attr(x)` | `"a"` |
| `attr(title)`, computed, the element's `title` being `T` | `attr(title)` | `"T"` |
| `none`, computed | `none` | `normal` |
| `url(http://a.test/x.png)`, computed | `url(http://a.test/x.png)` | `url("http://a.test/x.png")` |
| `"a"/"alt"`, as the style keeps it | `"a"/"alt"` | `"a" / "alt"` |
| `"a" b`, as the style keeps it | `"a" b` | nothing: the declaration is dropped |
| a bare `a`, as the style keeps it | `a` | nothing |

The last two are kept in a `style` attribute and in a rule alike (the
rule's `cssText` has them), and computed.

Phase 1036 resolves `none` on elements and computes string-only lists and
plain lowercase ASCII `attr(name)` values (including missing attributes) on
elements and `::before`/`::after`. The declared value is unchanged. On a
336-line independent trial Chromium disagreements fell from 150 to 18, with
none lost; see [phase 1036](docs/phases/1036-computed-content-strings.md).

Phase 1040 computes `attr(name, "fallback")` when the fallback is one or
more string tokens, on elements and pseudos, without changing the declaration.
A present empty attribute still wins. The 273-line Chromium trial goes from
199 to 113 differences, 86 mended and none lost; see
[phase 1040](docs/phases/1040-computed-content-attr-fallback.md).

Phase 1045 computes adjacent string and supported `attr()` runs around
counter functions and quote keywords, leaving declarations unchanged. On 729
independent Chromium answers, differences fell from 459 to 27 with none lost;
see [phase 1045](docs/phases/1045-computed-content-mixed.md).

Phase 1056 combines string and supported attribute runs around simple URL
tokens and serializes those URLs, with 165 mended and none lost in an
891-answer Chromium matrix; see [phase 1056](docs/phases/1056-computed-content-url.md).

Phase 1274 takes two rows of the table: the slash of alternative text is
written with a space either side (`\"a\" / \"alt\"`), and a declaration that is
no `content` value (a bare word, a digit, a second slash, a dangling slash)
is dropped, in a style attribute, through the setter and in a rule, so the
value before it stays. Measured against Chromium 158 and identical line for
line (`docs/probe-1274/`); see [phase 1274](docs/phases/1274-the-computed-content-keeps-its-text-as-written.md)
and [finding 1274](docs/findings/1274-a-content-value-that-is-not-content-was-kept-and-its-slash-was-not-spaced.md).

Phase 1760 ([phase](../phases/1760-content-url-escaping.md),
[finding](../findings/1760-the-content-url-was-serialized-as-text.md)) takes the
computed half of the escaped/non-ASCII/whitespace URL clause: a `url()` in a
computed `content` now decodes its CSS escapes (`\ ` is a space, `\28 ` a
parenthesis, `\"` a quote) and, when the address is absolute, writes the URL
parser's serialization with the space, the quote and the non-ASCII bytes
percent-encoded — nine rows measured against Chromium 158.0.0, all nine agreed.
The declaration's own text keeps the unencoded space, as the browser does. What
the phase leaves: two declaration-side divergences it met on the way (the setter
re-serializes `url(https://a.test/a\28 b.png)` with a stray `)` where Chromium
does not, and `content: url(https://a.test/a b.png)`, an unquoted url-token with
a raw space, is accepted where Chromium drops the declaration).

**Still open:** relative URLs need their parse-time base (so a relative address
cannot be percent-encoded as the browser encodes it); the declaration grammars
above; also
counter argument serialization, alternative text, replacement-element/pseudo inheritance and
typed, non-string-fallback or escaped-name `attr()` values, and uppercase
SVG names lost by declaration storage.
