# Phase 1827 — an escaped `url()` address survives the setter

**Phase 1827, finding 1827.** Task
[1760-the-declaration-door-refuses-an-escaped-url-token](../tasks/1760-the-declaration-door-refuses-an-escaped-url-token.md),
which Phase 1760 filed after its own sendback: the `style`-attribute door keeps a `content` `url()` whose
address holds a CSS escape and computes the browser's answer, and `style.setProperty` dropped the declaration
outright. That task is this phase's, and it is done.

## What was wrong

Written through `setProperty`, then read back declared and computed. Chromium 158.0.0 by
`tools/watch/chrome.sh`, this engine by `build/litebird --run-script`, on `main` `6fe8e8b`:

| written through `setProperty` | Chromium 158 | before this phase |
| :--- | :--- | :--- |
| `content: url(https://a.test/a\ b.png)` | declared `url("https://a.test/a b.png")`, computed `url("https://a.test/a%20b.png")` | dropped: declared empty, computed `normal` |
| `content: url(https://a.test/a\28 b.png)` | declared and computed `url("https://a.test/a(b.png")` | dropped |
| `background-image: url(https://a.test/a\ b.png)` | `url("https://a.test/a b.png")` | dropped, computed `none` |
| `cursor: url(https://a.test/a\ b.png), auto` | `url("https://a.test/a b.png"), auto` | dropped |
| `content: url(https://a.test/a\.png)` (an escaped dot) | `url("https://a.test/a.png")` | same |
| `content: url("https://a.test/a\"b.png")` (a quoted address) | `url("https://a.test/a%22b.png")` | same |
| `color: \72 ed` (an escape outside a url) | `red` | same |

The `style` attribute and a rule accepted all of them throughout, so nothing in the value's serialization was
wrong: one door was, and only for escapes that decode to a delimiter — a space, a parenthesis or a quote. An
escaped dot survived because a dot is not one.

## The cause

`set_value` (`src/js/DomStyleBindings.cpp`), the one setter every `setProperty`, `style.x = …` and
`cssText` write goes through, decoded escapes for the **whole value** before it asked whether the value held a
`<bad-url-token>`:

```cpp
const std::string text = … ? source : css_decode_escapes(source);
…
if (script_value_refused(text) || variable_call_invalid(text) ||
    css_holds_bad_url_token(text)) return;   // §4.3.6's bad url token, #1656
```

So `url(a\ b.png)` was decoded to `url(a b.png)` — a url token holding an unescaped space, which CSS Syntax 3
§4.3.6 calls a `<bad-url-token>` — and the check that Phase 1656 added refused the declaration. The escape was
being read as a character of the *value* when §4.3.6 makes it part of the *address*.

## The fix

One expression: the setter decodes its escapes outside a url only, through the helper a stylesheet's own parse
already uses (`css_decode_escapes_outside_urls`), so the bad-url check sees the token as it was written — an
escaped space is content of the address, not a space that ends it — and the url's own serializer, which
decodes and quotes the address it is handed (Phase 1056's and Phase 1760's work), writes the declared value.
No other line changed.

## Measured after

The nine rows above are identical to Chromium line for line, declared and computed, through `setProperty`,
with the attribute door and a rule as controls (`tests/suites/1827-an-escaped-url-address-survives-the-setter.cpp`,
which fails on `main` at `6fe8e8b`). `content`, `background-image`, `cursor`, `mask-image` and
`list-style-image` all agree, and `color: \72 ed` still reads `red`, so the escape decoding outside a url is
untouched.

## What this phase does not do

A relative address still resolves against nothing — Phase 1760's own limit, not this phase's — so a relative
`url(a\ b.png)` computes to its text and is not percent-encoded as a browser encodes a resolved one. Nothing
here changes what any of the four doors do with a url token that holds an **unescaped** delimiter (Phase
1752's rule stands: it is refused, as Chromium refuses it).
