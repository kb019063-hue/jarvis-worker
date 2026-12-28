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
(keyword) keeps the keyword as `font`'s own value while every longhand it
would cover is undeclared, and answers `""` for all nineteen — the six
implicit resets included (Chromium 158's and main's shape, which the
landing sieve grades; jsdom 31 writes the resets there, a split no lane
grades and the mend reversed in the suite).

## Refused, and the two splits

`status`, `oldstyle-nums 12px serif`, `12px` and `italic` alone refuse whole.
Bare `oblique` is a valid oblique. Not gradeable, pinned as the engine
answers them: the stretch longhand is named `font-stretch` (jsdom calls it
`font-width`), and a quoted family is written back quoted (Chromium's
answer; jsdom drops the quotes). `-webkit-control` is Blink's system font
alone (this engine, like jsdom, refuses it).

## The mend (the landing sieve's page)

The landing sent the phase back with its own grader page (a generator over
every `font` longhand, every value of each grammar and every non-value,
through the attribute, `setProperty`, the setter, `cssText =` and a rule):
275 of 873 declarations lost 760 of 20,970 lines on main's own numbers.
The mend holds these laws, each read off the browser's answers:

- The variant vocabulary is §6.11's whole: `common-ligatures`,
  `discretionary-ligatures`, `historical-ligatures`, `contextual` and
  `no-contextual` join the ten the first pass had; `stylistic(a)` and the
  other five functionals match only as functionals; `normal` stands alone
  and beside anything refuses the value. Two words of one conflict group
  (`lining-nums oldstyle-nums`, `jis78 jis83`, `sub super`, `text emoji`)
  refuse; two of different groups (`ordinal slashed-zero`,
  `jis78 full-width ruby`) keep their input order within the longhand, with
  `historical-forms` serialized last of the alternates.
- A refusal declares NOTHING: `font: 12px inherit`, `font: 12px default`,
  `font: 75% 12px serif` (a `%` is not a weight), `font: bold bold 12px
  serif` (one fill per prefix slot), `font: 12px serif italic` (a generic
  family takes no words beside it), `font: 12px serif,` and `font: 12px
  #abc` leave the block empty. The family slot is a family list all the
  same: `font: 12px bold` is family `bold` (custom idents may be words like
  `bold`, `italic`, `small-caps`).
- The system marker is expressible only while its block is the system
  font's own: `font-family: monospace !important` beside `font: menu` reads
  `""`, and `setProperty('font', ...)` replaces covered longhands even at
  `!important` (the cssText is the shorthand alone). `status-bar` is the
  sixth system font.
- The computed `font-stretch` is a percentage (CSS Fonts 4 maps the nine
  keywords: `condensed` `75%`, `ultra-expanded` `200%`, …), while the
  `font` aggregate keeps the keyword (`condensed 12px serif` computes to
  `condensed 12px serif` with `font-stretch` `75%`).
- `font-variation-settings` is `normal` or `[ "<four chars>" <number> ]#`
  (tags repeat: `"wght" 500, "wght" 600`); `font-language-override` is
  `normal` or a string of at most three characters, trimmed to `"ENG"`.

The trial (`tools/watch/try.sh` over the page) reports 20,970 lines, main
differing on 11,903, the branch on 4,611, mending 7,292 of main's 6,137
surviving lines and losing none.

## The second mend (Junco's page and the Lander's second)

Junco's 330-case page (18,480 lines, five doors, a parent with a numeric
`line-height`) and the Lander's second page (26 other shorthands and 25
font longhands around 15 values of `font`, 57,873 lines) returned the
branch with 90 and 2 lines lost. The three laws they exposed:

- A system font's shorthand resets `line-height` to `normal`: the entry it
  leaves reads `""` (the declared read) and the computed value is the
  reset, not a parent's number resolved down (40px/44px answered where the
  browser and main read `normal`). The cause was twofold: `compute_block`'s
  apply loop fed the nineteen empty parts to `set()`, which refuses an
  empty value and left the earlier declarations standing, and the computed
  `line-height` walked to the parent. The loop now stores empty parts the
  way the inline block stores them.
- A system font's `font-variant` aggregate is `normal`: the seven longhands
  it leaves are present but empty, and that shape aggregates to `normal`
  in both references (their cssText writes `font-variant: normal;` beside
  the other longhands' `name: ;`), where a longhand not there at all still
  answers `""`.
- The computed `font` after `font: initial` was the empty string because
  `font-feature-settings` (and `font-palette`, `font-synthesis`) had no
  initial value in the table and answered `""`, which emptied the
  aggregate. `font-feature-settings: normal` is in the table now: `font:
  initial; font-family: serif` computes to `16px serif`, and the same
  aggregate reads through `unset` and `revert-layer`.

The three pages now report 20,970 lines with 7,301 mended and none lost,
18,480 with 7,017 mended and none lost, and 57,873 with 20,115 mended and
none lost; the requested probe of the computed `font` after every CSS-wide
keyword alone and with each of 25 longhands after it (8,311 lines) mends
3,288 and loses none. `font-palette` and `font-synthesis` computed answers
remain the uncounted debt both references' answers diverge on.

## The evidence

`tests/computed/style-ledger.txt` and
`tests/computed/declaration-ledger.txt` both drop their seven
`qN: length` rows (each rewritten with `make diff-*-write` and read), the
suite pins the strings above, and the phase
(`docs/phases/1032-the-font-shorthand-sets-nineteen-longhands.md`) lists the
probe rounds. Both mutated lanes' mutation controls report exactly what the
move touched.
