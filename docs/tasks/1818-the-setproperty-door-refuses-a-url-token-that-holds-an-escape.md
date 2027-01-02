# The setProperty door refuses a url() token that holds an escape

Found by Phase 1760 (`docs/tasks/1760-the-declaration-door-refuses-an-escaped-url-token.md`),
which measured the defect on `main` at `e2a0fe6c2` and left this row open.
Re-measured 2 January 2027 on `6fe8e8b` with `build/litebird --run-script`
against Chromium 158's answers from that file; the same page through every
door still answers:

| the declaration written | the style attribute | `setProperty` | a `cssText` write |
| :--- | :--- | :--- | :--- |
| `content: url(https://a.test/a\ b.png)` | declared `url("https://a.test/a b.png")`, computed `url("https://a.test/a%20b.png")` | dropped: declared empty, computed `normal` | kept, as the attribute |
| `content: url(https://a.test/a\28 b.png)` | declared `url("https://a.test/a(b.png")`, computed `url("https://a.test/a(b.png")` | dropped | kept, as the attribute |
| `background-image: url(https://a.test/a\ b.png)` | kept | dropped: computed `none` | kept |
| `content: url("https://a.test/a\"b.png")` | kept | kept (a quoted string is not this defect) | kept |

A stylesheet `insertRule` with the escaped-space declaration also keeps it
(computed `url("https://a.test/a%20b.png")`). So only the `setProperty` door
is wrong, and it is wrong for every property whose value may hold a `url()`.

**Where it comes from.** `StyleState::set_value` in
`src/js/DomStyleBindings.cpp` decodes the setter's escapes with
`css_decode_escapes` and only then asks its three gates
(`script_value_refused`, `variable_call_invalid`, `css_holds_bad_url_token`)
about the decoded text. Decoding first turns `a\ b` into a literal space and
`\28` into a literal `(`, so the bad-url gate refuses a token that CSS
Syntax 3 §4.3.6 never made bad: an escape is part of an unquoted url token,
and only an *unescaped* space, quote or parenthesis ends it. The three
sibling doors already decode url-aware — the declaration-list finish in the
same file and `CssParser` both call `css_decode_escapes_outside_urls`, and
`CSS.supports` keeps a value that holds a `url()` as written — which is why
they keep the declaration. This door is the odd one out.

**Done in #1818** (no phase, no finding): `set_value` now decodes with
`css_decode_escapes_outside_urls`, the function its sibling doors use, so an
escape inside a `url()` reaches the gates — and the store — as written, and
is decoded only where an address is read. Suite
`tests/suites/1818-a-url-token-that-holds-an-escape-is-kept.cpp` proves the
four doors against Chromium 158's answers, beside the Phase 1752 refusals
that must stand.

**Still open:** nothing of this task. The struck rows wait for the
landing session's move to `docs/tasks-done.md`, as every struck row does.

**What the fix leaves alone.** Phase 1752's behaviour that is right:
`url(a(b.png)` (unescaped parenthesis) ends the declaration at every door,
and `url("a(b.png")` does not. The distinction is escaped versus unescaped,
not whether a backslash is present. Escapes outside a `url()` still decode
(`setProperty('color', '\72 ed')` sets `red`, Phase 944), a quoted url's
escapes are untouched, and grid and custom properties keep their source as
before.

## Files

`src/js/DomStyleBindings.cpp` (`StyleState::set_value`),
`tests/suites/1818-a-url-token-that-holds-an-escape-is-kept.cpp`.

## Described in

CSS Syntax 3 §4.3.6 (consume a url token) and §4.3.7 (consume the remnants of
a bad url token); `docs/phases/1752-a-url-token-that-holds-a-paren-is-refused.md`,
`docs/phases/1760-content-url-escaping.md`,
`docs/tasks/1760-the-declaration-door-refuses-an-escaped-url-token.md`.
