# Phase 1760 — the `content` `url()` decodes its escapes and encodes an address

**Phase 1760, finding 1760.** Task 972 (`docs/tasks/972-the-computed-content-of-an-element-is-its-text-as-written.md`)
lists what is left of the computed `content`; its "Still open" paragraph names
"escaped, non-ASCII or whitespace-bearing URLs". Measured against Chromium 158.0.0, that clause is narrower
than it reads and covers two different things: the computed serialization of a `url()`, which is this phase,
and the declaration grammar around it, which is not.

## What was wrong

`getComputedStyle(el).content`, the declaration written in a `style` attribute (Chromium 158 by
`tools/watch/chrome.sh`, this engine by `build/litebird --run-script`; the pages and both outputs are in
`docs/probe-1760/`):

| `content` as written | before this phase | Chromium 158 |
| :--- | :--- | :--- |
| `url(https://a.test/a\ b.png)` | `url(https://a.test/a\ b.png)` | `url("https://a.test/a%20b.png")` |
| `url(https://a.test/a\28 b.png)` | `url(https://a.test/a\28 b.png)` | `url("https://a.test/a(b.png")` |
| `url("https://a.test/a\"b.png")` | `url("https://a.test/a\"b.png")` | `url("https://a.test/a%22b.png")` |
| `url("https://a.test/é.png")` | `url("https://a.test/é.png")` | `url("https://a.test/%C3%A9.png")` |
| `url(é.png)` (relative) | `url(é.png)` | `url("é.png")` |
| `url("a\(b.png")` (relative) | `url("a\(b.png")` | `url("a(b.png")` |
| `url("a b.png")`, `url("é.png")`, `url("#frag")`, `url(https://a.test/x.png)` | same as Chromium | — |

The four rows of the last line already agreed, and they agreed for two different reasons: the two plain
absolute addresses were resolved by Phase 1056's path, and the three relative ones were *kept as written*,
which happens to be what the browser answers for them. Nothing in the engine decoded a CSS escape or wrote a
percent-encoded address; a value that needed either kept its former answer.

The declared value is a different matter and already agreed where the computed one did not:
`el.style.content` after `url(https://a.test/a\ b.png)` is `url("https://a.test/a b.png")` in both, so the
address is kept unencoded where the declaration is written and encoded where it is computed.

## The rule

- **The escape** (CSS Syntax 3 §4.3.6): inside a string or a url-token, `\` followed by a code point is that
  code point; `\` followed by up to six hex digits and one optional whitespace character is that code point;
  a backslash before a newline is a line continuation and disappears. A trailing backslash is not an escape.
- **The token**: a url-token that is not quoted cannot hold a space, a quote or a parenthesis *unless it is
  escaped*, so `url(a\ b.png)` is a URL with a space in it and `url(a b.png)` is not a URL at all.
- **The address**: an absolute address computes to the URL parser's serialization, which is where the
  percent-encoding comes from (`%20`, `%22`, `%C3%A9`), while the characters a URL may hold — a parenthesis,
  say — stay as they are. A relative address has no base here, so it stays its own decoded text.
- **The serialization**: a computed `url()` is quoted, and the string is escaped as any CSS string is
  (`\"`, `\\`, a newline as `\a `).

## The fix

All of it in `src/js/DomStyleBindings.cpp`, in the `content` grammar:

- `function_end`, the scan that finds a function's closing parenthesis, used to refuse a backslash outright
  ("escaped identifiers are not this grammar"). It now passes an escaped character, and a hex escape with its
  terminator, whole — otherwise `url(https://a.test/a\ b.png)` never reached the URL code at all.
- `decode_css_escapes` is the rule above, written once: `\ ` is a space, `\HHHHHH` a code point through the
  existing `append_utf8`, a backslash before a newline a continuation, and a trailing backslash refuses the
  value, which then keeps its former answer.
- `encode_url_unsafe` writes the address's bytes, percent-encoding a space, `"`, `<`, `>`, a backtick, `{`,
  `}` and every byte of a non-ASCII sequence, and leaving an existing `%XX` alone.
- The url branch of `computed_content_mixed` takes the argument (unquoted if quoted), refuses a raw space,
  quote or parenthesis in an unquoted token, decodes the escapes, and then either hands the text to
  `Url::parse` for the address it serializes or keeps it as a relative one. The result is written through
  `css_quote_string`, so the quoting and the escaping are the string serialiser's and not a second
  implementation.

## Measured after

All nine rows of the probe agree with Chromium 158.0.0 (`docs/probe-1760/engine.out` against `chrome.out`).
`tests/suites/1760-content-url-escaping.cpp` pins the six rows that changed, the four that already agreed, and
the declared value that must stay unencoded; it fails on the base of this branch. The whole-suite run is the
one in the pull request.

## What this phase does not do

- **Relative addresses still have no parse-time base**, so `url("a b.png")` cannot become
  `url("https://a.test/a%20b.png")` as a browser makes it; it stays the relative text. That is the other half
  of the task's URL clause and needs the base a declaration was parsed with, which is a change to declaration
  storage rather than to this serializer.
- **One declaration-side divergence, met while measuring and filed as a task of its own**: since Phase 1752
  (`6e49c0458`, the url-token rule at the declaration doors) `style.setProperty('content', 'url(a\ b.png)')`
  and `url(https://a.test/a\28 b.png)` are **dropped**, so the value before them stays; Chromium 158 accepts
  both and computes `url("https://a.test/a%20b.png")` and `url("https://a.test/a(b.png")`, and this engine's
  `style`-attribute door accepts them too and computes the same answers. The computed serializer is right on
  the text it is given, so the suite reads those two rows through the attribute and the declaration door is
  [its own task](../tasks/1760-the-declaration-door-refuses-an-escaped-url-token.md). The second divergence
  this phase found — the setter writing a stray `)` for a hex-escaped parenthesis — went with Phase 1752's
  rewrite of that serialiser and no longer exists: five of five declared values now agree with Chromium.
- Counter argument serialization, alternative text, replacement-element and pseudo inheritance, typed or
  escaped-name `attr()` values and uppercase SVG names remain as the task file records them.
