# The source text that was kept

**Finding 1122.** Phase 961 made a string-only `content` value serialize as
a CSS string; everything else kept the source text. Chromium 158 does not
keep it, in four different ways, and each had its own cause here.

Where the references serialize canonically, this engine echoed the source:
`font-family: 'Arial'` read back with its single quotes, `quotes: "\2018"`
read back as the hex digits with the backslash of their escape dropped, a
quoted `grid-template-areas` cell rejected its own escapes, and a `url()`
was cut at the first `)` even when a backslash quoted it — the declaration
then fell to a path that kept the raw token. The blanket escape-decode at
the declaration level was itself the culprit for URLs: decoding
`url(x\).png)` to `url(x).png)` before any grammar saw it destroys the
token boundary the backslash was holding, so no later scan can recover the
address.

Where the references recover, this engine did not: a raw newline inside a
string is a parse error that ends the string token (CSS Syntax 3 §4.3.4),
the declaration it is in is invalid, and there is no recovery — the
declarations after it are dropped with it, while the ones before it stand.
This engine kept the newline inside the value and carried on. And an
EOF-closed string keeps the whitespace that is inside it — `content: "x `
is `content: "x "` in both references — where the declaration path trimmed
it away.

## Where the rules live

The newline kill and the trim rule are in `parse_declarations`
(`src/js/DomStyleBindings.cpp`), with `trim_declaration_value` deciding
when the back of a value may be trimmed at all. `normalize_quotes` now
hands each string token to `canonical_content_strings`, the decoder Phase
961 wrote for `content`. The family rule is `font_family_name`, called from
`normalize_value` for `font-family`/`font` and from the `font` shorthand
expander in `expand_inline_shorthand`. URLs are scanned escape-aware in
`canonicalize_css_value`, decoded after the scan, and protected from the
declaration-level decode by `css_decode_escapes_outside_urls`
(`include/litebird/css/CssText.hpp`); the `cursor` validator's address scan
in `src/css/CssParser.cpp` uses the same boundary. `grid_parse_areas`
(`include/litebird/css/GridGrammar.hpp`) decodes the row string before its
cells are looked at.

## What is still open

Where the two references disagree nothing is graded: jsdom writes a quoted
family with spaces without its quotes and spaces `font`'s slash differently
from Chromium, and the suite holds Chromium's answer. The family rule's
bare form is the identifier subset — a name outside it is written quoted,
which is the conservative side. Custom properties and `var()` contents keep
their source as both references do, and this is not a full CSS Syntax
tokenizer: the rules are the ones the probes asked for and no more.
