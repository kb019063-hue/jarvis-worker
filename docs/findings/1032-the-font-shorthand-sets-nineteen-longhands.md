# Finding 1032: the `font` shorthand sets all nineteen of its longhands

Task `docs/tasks/814-font-sets-six-longhands-not-nineteen.md`, whose seven
Phase-814 disagreements were all one cause. Measured against jsdom 31.0.0
and Chromium 158.0.0 together (forced three-way probe rounds; the
declaration-API and declaration-list lanes grade `length` only).

## The law

A `font` declaration writes nineteen longhands — the twelve CSS2 longhands
with `font-variant` expanded to its seven sub-longhands — every one spelled
(`font-variant-ligatures`, `font-variant-alternates`, `font-variant-caps`,
`font-variant-numeric`, `font-variant-east-asian`,
`font-variant-position`, `font-variant-emoji` among them), and the seven
longhands the shorthand does not spell take their CSS Fonts 4 §6.2 reset
values (kerning `auto`, size-adjust `none`, feature-settings `normal`,
variation-settings `normal`, language-override `normal`, optical-sizing
`auto`). The engine set six before this phase: the seven variant longhands
had no vocabulary here at all.

`font-variant` is the seven's shorthand: a set writes the seven (`length`
7), the shorthand reads back as one value with the parts in grammar order
(ligatures, alternates, caps, numeric, east-asian, position, emoji), and
with any of the seven missing the shorthand reads `""` while the cssText
lists the longhands present.

`font` reads back as one value `[style || variant || weight || stretch]
size [/ line-height] family`, and collapses into one `font` cssText line
only when the whole block is expressible in §6.2's grammar (the variant slot
takes `normal` or `small-caps` only) and the implicit longhands sit at their
resets. Otherwise the cssText writes the nineteen lines. A system font
(keyword) keeps the keyword as `font`'s own value, answers `""` for the
sixteen longhands the shorthand does not spell and the reset values for the
six it cannot (jsdom's split; Chromium answers `""` for those six too — not
gradeable, pinned in the suite).

## Refused, and the two splits

`status`, `oldstyle-nums 12px serif`, `12px` and `italic` alone refuse whole.
Bare `oblique` is a valid oblique. Not gradeable, pinned as the engine
answers them: the stretch longhand is named `font-stretch` (jsdom calls it
`font-width`), and a quoted family is written back quoted (Chromium's
answer; jsdom drops the quotes). `-webkit-control` is Blink's system font
alone (this engine, like jsdom, refuses it).

## The evidence

`tests/computed/style-ledger.txt` and
`tests/computed/declaration-ledger.txt` both drop their seven
`qN: length` rows (each rewritten with `make diff-*-write` and read), the
suite pins the strings above, and the phase
(`docs/phases/1032-the-font-shorthand-sets-nineteen-longhands.md`) lists the
probe rounds. Both mutated lanes' mutation controls report exactly what the
move touched.
