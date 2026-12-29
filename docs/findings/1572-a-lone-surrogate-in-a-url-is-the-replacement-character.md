# What a lone surrogate in a URL became, and where the conversion belongs

Six subtests of the `url/` family asked for U+FFFD and were answered with the
surrogate itself. This is what each of them was, and why the fix is in the
parser and not in the caller.

## The six rows, and what each expected

| file | the subtest | it expected | Litebird answered |
| :--- | :--- | :--- | :--- |
| `url/a-element.html` | `Parsing: <http://www.google.com/asdf#U+d800>` | `%EF%BF%BD` | `%ED%A0%80` |
| `url/a-element.html` | `Parsing: <http://example.com/U+d800𐟾U+dfff﷐﷏﷯ﷰ￾￿?…>` | `%EF%BF%BD` | `%ED%A0%80` |
| `url/a-element.html` | `Parsing: <b/c> against <http://example.com/U+d801/b>` | `%EF%BF%BD` | `%ED%A0%80` |
| `url/a-element-xhtml.xhtml` | the same three | `%EF%BF%BD` | `%ED%A0%80` |

The second and third are the same defect seen from two sides: one is a lone
surrogate written in the *base* URL, the other one in the reference, and the
answer is the fragment of the resolved URL either way.

`%ED%A0%80` is not a random wrong answer: it is the three-byte UTF-8 form of
U+D800, which is what an encoder that keeps surrogates writes. The standard's
UTF-8 encoder does not: the Encoding Standard's UTF-8 encoder returns an error
for a surrogate, and the error handler's replacement is U+FFFD. So the bytes
were wrong by exactly the rule that decides what a surrogate is worth.

## Why the two paths disagreed

The URL constructor and an element's `href` reach the parser by different
roads, and only one of them converted the string first:

- **The constructor** takes a USVString. `src/js/DomUrlBindings.cpp`'s
  `to_usv()` does the WebIDL conversion — `text.is_well_formed() ?
  text.str() : text.to_well_formed().str()` — so an unpaired surrogate is
  already U+FFFD before the parser sees it. `new URL('http://example.test/#\ud800').href`
  was **already** `http://example.test/#%EF%BF%BD`, and still is.
- **An attribute** is a DOMString. `src/js/DomBindings.cpp` reads the
  attribute's bytes and hands them to `Url::parse()` unchanged, because the
  DOM's strings are stored as bytes and a DOMString may hold an unpaired
  surrogate.

So the defect was never in the URL parser's own rules: it was that the string
the parser was given was not the string the standard says it is given.

## Where the fix belongs, and why not in the DOM

Two places could have fixed it: `src/js/DomBindings.cpp`, where the attribute's
bytes are read, or `src/net/UrlParser.cpp`, where the parser's input is
copied. **The parser is the right place**, for three reasons.

1. **The parser's input is a scalar value string, and that is the parser's
   own precondition.** The URL Standard's basic URL parser works on code
   points; a surrogate is not one. Fixing the input at the boundary of the
   parser makes the precondition true for every caller, instead of true for
   the callers that remembered.
2. **The other callers need it too.** A `<base href>`, a `url()` in a
   stylesheet, an import map's address, a `fetch()` URL — each of those is a
   DOMString or a string that may hold a surrogate, and each reaches the
   parser through `Url::parse()`. Fixing the DOM would have left the rest.
3. **The file was free.** `src/js/DomBindings.cpp` was claimed by an open pull
   request on 28 December (#1515) and `src/css/CssParser.cpp` and
   `src/dom/Node.cpp` by others, so the other two defects Phase 1492 found
   could not be taken that day. `src/net/UrlParser.cpp` was claimed by nobody.

The rule the fix states is the standard's: the string the URL parser is given
is a string of scalar values, and a surrogate is not a scalar value, so it is
U+FFFD.

## What the rule does not touch

- **A surrogate pair.** U+D83D U+DE00 is one character with two code units;
  the parser writes its UTF-8, `%F0%9F%98%80`. The suite holds it.
- **Percent-encoded bytes.** `%ED%A0%80` in a URL is three bytes of text, not
  a surrogate. The parser does not decode the fragment and does not touch it.
  The suite holds it too.

## The measure

`make wpt`: **19,735 / 20,800 subtests in 507 files, 1,065 fail as listed, 0
not listed**, six more passing than `main`'s 19,729, and six rows gone from
`tests/wpt/expected-failures.txt`. The word `lone-surrogate-in-fragment` has no
rows left and is gone from `tests/wpt/README.md`'s table;
`anchor-reflection-url-data` is one row rather than five.
