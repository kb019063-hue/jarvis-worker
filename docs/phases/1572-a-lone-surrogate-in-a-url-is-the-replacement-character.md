# A lone surrogate in a URL is the replacement character

Phase 1492 re-vendored the web-platform-tests copy and found, among the fifteen
failures it uncovered, two rows in `url/a-element.html` and
`url/a-element-xhtml.xhtml` that asked for something the URL parser does not do:
a lone surrogate in a URL is kept as itself. This phase makes it the replacement
character, which is what the standard asks for, and takes six rows off the list.

## What was wrong

The rows were:

```
url/a-element.html    Parsing: <http://www.google.com/asdf#U+d800> against <about:blank>
url/a-element-xhtml.xhtml  Parsing: <http://www.google.com/asdf#U+d800> against <about:blank>
```

and the test expects the fragment to be `%EF%BF%BD` — the percent-encoded form
of U+FFFD. Litebird answered `%ED%A0%80`: the three-byte UTF-8 *form* of the
surrogate U+D800 itself, which is what a WTF-8 encoder writes.

The reason is where the string becomes bytes. WebIDL's USVString conversion
replaces an unpaired surrogate with U+FFFD, and the URL Standard's parser is
given a string of scalar values, so a surrogate is not a character it can hold.
The URL constructor already does that conversion — `src/js/DomUrlBindings.cpp`'s
`to_usv()` reads `text.to_well_formed()` — which is why
`new URL('http://example.test/#\ud800').href` was already right. An **attribute**
is a DOMString, and a DOMString may hold an unpaired surrogate; the parser was
given those bytes unchanged, and wrote them out unchanged.

## What this phase did

`src/net/UrlParser.cpp`, in the one place where the parser's input is copied
into the string it works on, now writes U+FFFD's `EF BF BD` in place of the
three-byte form of an unpaired surrogate (`ED A0 80` to `ED BF BF`). It is one
rule, in one file, and every caller gets it: an element's `href`, a `<base>`'s
`href`, a `url()` in a stylesheet, an import map's address, a `fetch()`'s URL.

The rule is the standard's own: a surrogate is not a scalar value, and the
scalar value string that replaces it has U+FFFD in that place. It is what
WebIDL's USVString conversion does, and what a browser does with an attribute
that holds one.

## Measured

`make wpt` on this tree: **19,735 / 20,800 subtests in 507 files, 1,065 fail as
listed, 0 not listed** — six more passing than the 19,729 of `main`, and the six
rows are gone from `tests/wpt/expected-failures.txt`:

| row | word it had |
| :--- | :--- |
| `url/a-element.html`, `Parsing: <http://www.google.com/asdf#U+d800>` | `lone-surrogate-in-fragment` |
| `url/a-element.html`, `Parsing: <http://example.com/U+d800𐟾U+dfff…>` | `anchor-reflection-url-data` |
| `url/a-element.html`, `Parsing: <b/c> against <http://example.com/U+d801/b>` | `anchor-reflection-url-data` |
| `url/a-element-xhtml.xhtml`, the same three | the same two words |

The `lone-surrogate-in-fragment` word is therefore gone from
`tests/wpt/README.md`'s table, and `anchor-reflection-url-data` is one row
rather than five.

## What was not changed, and why it is right

- **A surrogate that is not alone is left alone.** U+D83D U+DE00 is the emoji;
  the parser writes its UTF-8, `%F0%9F%98%80`. The suite says so.
- **A percent-encoded lone surrogate is left alone.** `%ED%A0%80` is three
  bytes of text, not a surrogate; the parser does not decode it and does not
  touch it. The suite says so.
- **The URL constructor is unchanged.** It already converted the argument to a
  scalar value string, and the suite says that too, so the two paths that
  reach the parser are known to agree.

## The suite

`tests/suites/1572-a-lone-surrogate-in-a-url-is-the-replacement-character.cpp`
holds the five cases above. `src/net/UrlParser.cpp` is a file nobody else had
claimed, which is why this defect — the smallest of the three Phase 1492
found — was the one that could be taken at once: the `flex` shorthand's parser
is in `src/css/CssParser.cpp` and `Node::normalize()`'s is in `src/dom/Node.cpp`,
and both were held by other pull requests on 28 December.
