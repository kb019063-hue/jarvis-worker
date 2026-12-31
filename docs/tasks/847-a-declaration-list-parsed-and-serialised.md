# A declaration list, parsed and serialised by three implementations

**A declaration list, parsed and serialised** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md), [finding](docs/findings/847-what-a-declaration-list-parses-to.md)): Phases 806 and 814 built the two CSS differentials this repository has — what a declaration *computes to* and what the `CSSStyleDeclaration` a script writes with *does*. Neither asks the parser underneath both: a declaration list is a string a page writes, an error-recovery procedure consumes, and a serialiser writes back. This lane asks this engine's parser and serialiser, jsdom cssstyle's and Blink's the same questions about the same text, and grades an answer only where the two references agree.

A probe run before the pull request was opened, over 25 declaration lists, found jsdom 31.0.0 and Chromium 158.0.0 agreeing on **49 of 50** answers — down to `width: calc(10px + 2em)` coming back `calc(2em + 10px)`, `background: url(a.png)` coming back `url("a.png")`, `margin: 1px 2px 3px 4px 5px` being refused whole, `margin: 1px 2px 3px` expanding to four longhands, a duplicate keeping the last declaration and its `!important`, and `color: red !important junk` being refused. Two implementations agreeing on that text is what makes the text an expectation.

**What Phase 1203 did** ([phase](docs/phases/1203-declaration-list-boundary-differential.md), [finding](docs/findings/1203-declaration-list-reference-divergences.md)): expanded the corpus with declaration-boundary and custom-property token-stream cases; diagnosed three reference-agreed engine divergences and one oracle disagreement; kept the ledger empty. The vocabulary has 126 lists. The 400-case seed-3 run graded 11,764 answers with 331 exclusions and zero engine disagreements; the 1,000-case seed-2 run graded 29,563 answers with 847 exclusions and zero engine disagreements. The 200-case seed-1 baseline also passed with zero disagreements.

**What Phase 1315 did** ([phase](../phases/1315-margin-comments.md),
[finding](../findings/1315-margin-comments.md)): concrete `margin` components separated by comments
now remain separate at the cssText/attribute/script doors, before escape decoding. The first
example below is accepted and expands correctly through all five measured doors. A mixed
CSS-wide keyword is rejected rather than accepted as one side. The 259-snapshot trial has
**95 mended, LOST 0**, with both references agreeing on all 259 expectations. The suite fails on
base `85b1881` and passes fixed. The repeated-custom-property order cause was independently
resolved in Phase 1278; it is not changed by Phase 1315.

**What Phase 1453 did** ([phase](../phases/1453-a-block-a-page-wrote-keeps-its-semicolons.md),
[finding](../findings/1453-a-block-a-page-wrote-was-cut-at-its-first-semicolon.md)): turned the nest
level of CSS Syntax 3 §5.4.2 on for the doors a page writes a declaration list through — the
attribute, a `cssText` write, `setInlineCSSStyleDeclaration` and the cascade's read of the attribute
— so `--x: { a: b; c: d }` is one declaration whose value is the block, and an unmatched `}` in a
written list drops the declaration it stands in instead of ending it. The same nest level was then
turned on in `CssParser::parse_declaration`, the parser behind layout: a width written after a block
computes (`25px`, as both references answer) and a width written inside one does not. And the mark of a
nested item is now set only once the item is one, so `#r { top: {a; b}; color: red }` keeps
`color: red` in the rule (as do `.9x`, `@nope` and a run written before the bad prelude), which is
finding 1203's "the declaration written into a selector" closed from the object model's side.
The five block-valued lists
joined the corpus: 18 custom-boundary lists, 131 in all. The 200-case run grades 5,982 answers with
143 excluded and 0 disagreements; 11,760 with 335 at 400 cases seed 3; 29,639 with 771 at 1,000 cases
seed 2; the ledger holds no line, and the parent's engine fails 116 of the same answers.

**Still open:** the `setProperty` value parser, which stores four lists both references refuse, and a
semicolon inside a `var()` fallback (`--x: var(--y, 1px; 2px)`); the nested rules a style rule
holds, which `cssRules` does not expose (`#e { a:hover { color: red }; width: 5px }` is two rules in
both references, none here — row 10's ledger); and the broader
[comment token-boundary follow-ups](1315-comment-token-boundaries.md), including nested-function
comments, the closed-rule hex-escape boundary, other properties and pending token streams.
The full fixture retains 27 existing differences; none are added to an expectation ledger.
The lane's ledger remains empty. The historical probe examples below distinguish the fixes
from the still-open cause.

**What Phase 1514 did** ([phase](../phases/1514-a-variables-semicolon-ends-the-value.md),
[finding](../findings/1514-a-var-argument-list-was-stored-verbatim.md)): shut that `setProperty`
value parser, and the `var()` fallback with it. A `var()` call's argument list is a value
(CSS Variables 1 §3), so a semicolon at the top level of it ends the value instead of filling in a
fallback and a call with nothing before its first comma names nothing to substitute: either one
leaves no declaration, at the attribute, at a `cssText` write, in a sheet and through
`setProperty` alike — `--x: var(--y, 1px; 2px)`, `--x: var()`, `--x: calc(var())` and
`--x: (var(a; b))` answer empty string, `0` and nothing, and `width: var(--y, 1px; 2px)` computes
the page's own width instead of painting the fallback's `1px`. One scan,
`CssParser::variable_call_invalid`, called from all three readers of a value, the way
`declaration_end` is shared. The four lists the parser stored are refused now too — a top-level
semicolon, a top-level `!` and an unmatched `}` — through `script_value_refused`, which is
`StyleState::set_value`'s alone: the same text as a declaration list (`--x: {a}; color: red`) is two
declarations and both references keep both, which this engine already answered correctly at the list
doors. `func(a; b)`, `{a; b}`, `[a; b]`, `var(--a,)`, `var(--y, url(a;b))`, `red\;blue` and
`red \!important` are the controls, kept — and so is a name an escape spells, which the first
draft read backwards: CSS Syntax 3 §4.3.4 makes `a\var()` the function `avar` and `foo\2d var()`
`foo-var`, while `\76 ar(a; b)` is `var(a; b)`, and the trial that found it is in the finding.
Fourteen lists joined `CUSTOM_BOUNDARIES`, 18 to 32 and the corpus 131 to 145, and 23 values joined
the style-api corpus, which puts 191 `var()`- and escape-bearing operations among the 1,105 its
200 cases sample. The 200-case declaration run grades 6,009 answers with 116 excluded and 0
disagreements; 11,796 with 299 at 400 cases seed 3; 29,722 with 688 at 1,000 cases seed 2; the
style-api run grades 4,394 with 78 excluded; both ledgers hold no line. What remains
open of it: `--x: var(--y, {a; b})`, `--x: var(--y, var(z; 1))` and `--x: var(a\; b)`, where jsdom
31.0.0 and Chromium 158.0.0 do not agree with each other, and the comment token streams of
[1315](1315-comment-token-boundaries.md). Measured again on Phase 1555's head, four more shapes
stand apart from the two references, none of them the scanner's: a value an escape spells is
written back **decoded** through `setProperty` (`margin-top: \76 ar(--y)` reads `var(--y)`, and
`cssText` with it) where both references give back the text the script handed — through a `style`
attribute this engine writes it as given, so the door is the script's; `setProperty('--\79',
'7px')` declares `--y` here and a name of five literal characters in both references, while the
parsed doors agree all three ways (`--\79: 7px` in an attribute is `--y` everywhere);
`--x: --var(a; b)` and `--x: --func(a; b)` are kept here and refused by both references, which is
a dashed ident in front of a bracket at a custom property's value door; and an invalid value in a
`<style>` rule aimed at an SVG element reads back as it was written (`fill: nonsense`,
`fill: 1var(--y)`, `fill: foo(1)`) where both references compute the initial `rgb(0, 0, 0)`, so it
is the presentation-attribute grammar and not a reference that was missed.

| Cause | Minimal input | References | Litebird |
|---|---|---|---|
| `var()` argument list | `--x: var(--y, 1px; 2px)` | Refuses the declaration, at every door | Fixed in Phase 1514 by one scan shared by the three readers of a value |
| Substitution scanner reads the substring `var(` | `--x: foo\2d var()`, `--x: \76 ar(--y)` | Substitutes an escaped spelling, and none of `1var(`, `#var(`, `@var(`, `foo-var(` | Fixed in Phase 1555 by the one token scan of CSS Syntax 3 §4.3.7, at the 72 places that ask it — #1613 measured them, 50 in `DomStyleBindings.cpp`, 13 in `StyleResolver.cpp`, 5 in `SvgRenderer.cpp`, 4 in `CssParser.cpp`, of which 57 were the literal pre-filters |
| Empty `var()` call | `--x: var()` | Refuses the declaration, at every door | Fixed in Phase 1514, nested calls and `url()` included |
| Value that is not a list | `setProperty('--x', '{a}; color: red')` | Refuses; the same text as a list is two declarations | Fixed in Phase 1514 in `StyleState::set_value` |
| Comment-separated margin shorthand | `margin: 1px/**/2px/**/3px/**/4px` | Accepts four-value margin | Fixed in Phase 1315 for concrete components |
| Custom-property block boundary | `--x: { a: b; c: d }` | Keeps token stream intact | Fixed in Phase 1453 at the written doors and in the parser behind layout |
| Repeated custom-property order | `--x: red; color: var(--x); --x: blue` | Emits `color` before `--x` | Fixed independently in Phase 1278 |

The oracle-only disagreement on `--x: red !important junk` remains ungraded because jsdom and Chromium differ.

## Files

`tools/computed/declarations.py`, `tools/computed/diff_declarations.py`, `tests/computed/declaration-ledger.txt`, `docs/phases/1203-declaration-list-boundary-differential.md`, `docs/findings/1203-declaration-list-reference-divergences.md`

## Described in

CSS Syntax 3 §5 (consume a declaration list, error recovery), CSSOM §6.2 (serialise a declaration), CSS Values 4 §3 (the grammars a value is checked against), `docs/phases/847-a-declaration-list-parsed-and-serialised.md`

## Note

`make diff-declarations` is the lane against its ledger; `python3 tools/computed/diff_declarations.py --verbose` prints every excluded question and every recorded one with the list that produced it. The default corpus is 200 cases at seed 1; expanded runs should also be kept green. The ledger may only fall.
