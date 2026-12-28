# Since Phase 993 a declaration with a backslash before a line break, or at its end, shows as it was written in the computed value: `animation-name: n\⏎one` computes to that text where the browser computes `none`; and a custom property's `!im\70 ortant` is written back with the escape

Found by the landing session on 10 December 2026, when it tried #993 (an
escaped identifier is read as what it spells; Tamarix) again after Junco's
watch had landed it at 01:43 UTC that day. `main` just before #993
(`580e696`) has these lines as Chromium 158 has them, and `main` with it
(`79a5e76`) has not: of the 9,650 lines of the page below #993 mends 1,014
and loses 16. The note in #993 (10 December) asks its agent for the mend;
this row is here so that it is not forgotten if no mend comes.

`⏎` is a line break in the source.

| the style attribute | read | Chromium 158 | `main` before #993 | `main` since #993 |
| :--- | :--- | :--- | :--- | :--- |
| `animation-name: n\⏎one` | `getComputedStyle(el).animationName` | `none` | `none` | `n\⏎one` |
| `counter-reset: n\⏎one` | `.counterReset` | `none` | `none` | `n\⏎one` |
| `transition-property: a\⏎ll` | `.transitionProperty` | `all` | `all` | `a\⏎ll` |
| `background-image: none\` | `.backgroundImage` | `none` | `none` | `none\` |
| `--x: abc !im\70 ortant` | `el.style.cssText` | `--x: abc !important;` | `--x: abc !important;` | `--x: abc !im\70 ortant;` |

The same five through a rule of a style sheet (the computed value, and the
rule's `cssText`).

**What the browser does.** A backslash before a line break is no escape
outside a string, and neither is one at the end of the value: the
declaration is not valid and is dropped, so the computed value is the
initial one. An escaped `!important` is `!important`: the property is
`important`, and the value is `abc`.

**What `main` did before #993** was right in these lines by coincidence: it
took the backslash and the line break away and read `none`, a declaration
the browser does not have, whose computed value happens to be the initial
one; and it kept `!important` in the custom property's value, never as its
priority (`getPropertyPriority('--x')` is empty before and since, and
`getPropertyValue('--x')` is `abc !important` before and
`abc !im\70 ortant` since, where the browser has `abc`). Right by
coincidence is right (`docs/rules/working-together.md`), so these 16 lines
are lost; the mend is not to go back to the coincidence but to drop the
declaration and to read the priority.

**The page that found it.** 1,061 declarations, generated: nineteen
properties (`width`, `margin-left`, `color`, `display`, `animation-name`,
`font-family`, `counter-reset`, `grid-area`, `content`, `quotes`,
`background-image`, `will-change`, `z-index`, `opacity`,
`transition-property`, `list-style-type`, `position`, `line-height`, a
custom property), fifty-eight values, and every value in eight to
twenty-two forms: as it is; each of its first characters as a hexadecimal
escape with a space, as six digits, and as itself behind a backslash; its
last character escaped with and without a space after; a backslash at the
end; `\0`, `\110000` and `\d800`; a backslash before a line break; and
`!important` with an escape in the word and in the `!`. Each is written
three ways (the style attribute, `setProperty`, a rule of a style sheet)
and read nine ways (the value, `cssText`, the priority and the computed
value of the attribute; value and `cssText` after `setProperty`; value,
rule text and computed value of the rule). Twenty selectors with escapes
are asked five things each. Of the 16 lost lines ten are a computed value
(`animation-name`, `counter-reset`, `transition-property` and
`background-image` with a backslash before a line break, the last one also
with a backslash at its end; each through the attribute and through a
rule) and six are the text of a custom property with `!im\70 ortant`
(three values, the attribute's `cssText` and the rule's). 2,163 lines of
the page differ from the browser with #993 as they did before it, among
them the declared value of all of these. Junco's page of 1,536 answers
(in #993) asked sixteen properties in twenty-four forms through the
attribute and `setProperty`, as value and `cssText`; it did not read a
computed value. The generator is in the note in #993.

Done is: the table reads as the browser's column, with a suite that holds
it, and the page above (or a wider one) loses no line that `main` has
right. `tools/watch/try.sh` runs such a page three ways.

**Done in Phase 1087.** The table now matches Chromium through the style
attribute and stylesheet; the original 9,650-answer page loses no lines.
See `docs/phases/1087-invalid-escapes-and-priority.md` for scope and the
remaining, unrelated CSS grammar and serialization differences.
