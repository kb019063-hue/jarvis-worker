# 1517. The outer insertRule scanner counted braces, not component values

[Phase 1517](../phases/1517-media-prelude-insert-rule-recovery.md) isolated the
remaining six `insertRule` failures from Phase 1307's 200-reading Chromium
trial. The outer scanner in `parse_inserted_rule` used one brace depth. A
`{` inside a media prelude could close that depth before the rule's actual
block, and a `}` under an open `(` or `[` was treated as a block delimiter.
The browser instead consumes balanced component values recursively.

The fix keeps a stack of `(`, `[` and `{` while scanning the outer rule.
Only a top-level semicolon ends a statement, and only the matching outer
`{` closes the rule. Strings, comments and escapes keep their previous
shielding; EOF recovery is left to `parse_rules`.

The focused result is 12 mended readings and 0 lost. All six cases now return
one inserted rule with Chromium's serialized first rule. The three unrelated
media serialization differences and the independent paint parser's broader
recovery remain outside this slice.
