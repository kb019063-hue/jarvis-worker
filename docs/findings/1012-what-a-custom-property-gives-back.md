# Finding 1012: what a custom property gives back

## What was measured

The fourteenth differential, `make diff-vars`: 200 pages, 49 questions, **2,981 graded
answers**, of which **2,068** disagreed on the build before this phase and **0** after.
Both references (jsdom 31.0.0 and Chromium 158.0.0) agree with each other on every one of
them, so there is no expectation to record and nothing to re-record.

## The causes, and where they came from

| answers | question | was | now |
| ---: | :--- | :--- | :--- |
| 108 | `inherited-chain` | `--a: var(--b)` read back `var(--b)` | `7px`, and inherited as `7px` |
| 108 | `fallback-comma` | `margin: var(--n, 1px 2px)` gave `0px` | `1px 2px` |
| 102 | `in-a-shorthand` | `margin: var(--m)` with `--m: 1px 2px` gave `0px` | `1px 2px` |
| 102 | `in-a-font` | `font: var(--f)` gave the initial size and line height | `italic 12px/1.5` as declared |
| 1,648 | the other sixteen questions | the reference answered as written | substituted, or unset |

The sixteen are the ones the row named: the reference on its own and the longhand it was
written into, a two-property page, the `style` attribute, inheritance one link down, a
child's override, `removeProperty`, an empty custom property, the case-sensitive name, a
fallback that names another reference, an empty fallback, an undefined reference with no
fallback, `calc()`, a value the grammar refuses, a cycle and an `!important` on one side.

## Why it is a defect and not a difference

CSS Variables 1 §3 makes substitution part of value computation: no computed value may
contain a `var()`. §3 also orders it **before a shorthand is decomposed** — so
`margin: var(--m)` with `--m: 1px 2px` is four sides whatever the shorthand's expander can
do at write time — and §3.1 makes a substitution that cannot be made *invalid at
computed-value time*, i.e. `unset`, rather than a dropped declaration. This engine did
neither: it answered the text, which is a claim a page can read (and a script can act on)
that the declaration was not applied.

The shorthand clause is the one that cost the most answers, and it is the one an
implementation gets wrong by taking the tokens apart too early. `error recovery` is not the
issue here: the expansion is not refused, it is simply done in the wrong order.

## The one the trial found

The landing session's independent page caught two answers this branch had made **worse**
than `main` (2 lost of 1,224, 262 mended): an **empty** custom property, inherited, with a
fallback written — `font-size: var(--x, 19px)` under `--x: ` — answered `19px` where
Chromium and `main` answer the parent's `12px`. A fallback is for a name no declaration
gives; an empty declaration is a value (§2), substitutes nothing, and leaves the
declaration invalid at computed-value time (§3.1), so an inherited property inherits. The
corpus now asks it twice — inherited, and inherited through a child's `--x: unset` — and
the reader separates the three answers a name can have: undefined, empty, and a value.

## The second trial, and what it caught

The landing session's page of 2,306 declarations mended 4,134 lines and lost 50, in two
causes, and both were in the *reader of the text* rather than in the substitution itself:
`1var(--a)` is one dimension token (`1var`) and a block, not a reference, so the letters
`var(` must be found as the function token and at a name boundary (46 lines); and an empty
custom property substituted into a `calc()` leaves `calc( + 1px)`, whose shape the engine's
own parser is forgiving about, so a substituted value has to be checked for well-formedness
before it is a length (4 lines). The corpus asks all of it now — the dimension, the
ident-prefixed function, a string, `url()`, `VAR(` against `var(--A)`, and the empty value
in a `calc()` on an inherited property and on one that is not.

## The third trial: where a token ends

The second page (28,081 answers, 732 mended, 48 lost) was all boundary work: `#var(--a)` is
a **hash token** and not a reference; a `calc()` that does not parse is still a fine *custom
property* value, so the maths check belongs only to values that are parsed; and a
substituted token list does not merge with what follows it — `calc(1px + var(--a)px)` under
`--a: 1` is invalid (the browser inherits 16px) rather than `1px`, and a custom property
written back keeps the tokens apart with `/**/` (`var(--a)px` reads `7px/**/px`). The corpus
asks all three.

## The fourth trial: the merge with `main`

The row went to two agents in turn (#1010, #1012) and #1010 landed first, so this branch
merged `main` (`c215a2e8`) and kept what it still mends. The merge itself was the fourth
trial, and its causes were the two implementations meeting:

| answers | question | was, at the merge | now |
| ---: | :--- | :--- | :--- |
| 67 | `quoted-var` | `"var(--a)"` read back `"7px"`: the substitution inside a string | the string, as written |
| — | `%` beside a token | `10px/**/%` and `e3/**/%`: a separator where no token would merge, because the test read one character | `10px%` and `e3%`, and `10/**/%` after a number |
| 4 | a sign before a number | `margin-left: var(--a)var(--b)` with `--a: +` and `--b: 88px` read `88px` | `0px`: `+ 88px` is no value, and in a `calc()` no separator at all |
| 6 | an empty substitution | `--x: 1 var(--a)` under `--a: ;` read `1` | `1 `, and two empty references one space |

`main`'s two substitution functions are calls into this lane's `substitute_vars` now, so the
file has one substitution rather than two. At the merge, the landing session's pages read
**LOST 0 on both** — `var` 3,628 differing on `main` and 2,588 with this branch (1,040
mended), `var2` 6,609 and 6,157 (452 mended) — and the corpus 0 of 2,981.

## The fifth trial: a failure, and a value

The third pair of pages (`var4` 1,823 lines, new; `var3` 6,558) found 26 lines, and all of
them were the same confusion in the reader: a failure it could not tell from a value.

| answers | question | was | now |
| ---: | :--- | :--- | :--- |
| 11 | an empty fallback | `--x: var(--z,)` was "nothing to substitute", so `--y: a var(--x) b` was empty and an own empty `--a` fell back to the parent's | `a  b`, and the element's own empty value |
| 5 | a cycle | `--a: var(--b, 1px); --b: var(--a, 2px)` gave `1px` and `2px`, `--a: var(--a, 1px)` gave `1px`, and `--a: var(--a)` over an inherited `9px` gave `9px` | nothing for every member of the cycle — while `margin-left: var(--a, 4px)` on a cyclic `--a` still takes its `4px`, which is what a fallback is for |
| 10 | a sign the page wrote | `calc(var(--a)- 1px)` was mended into `calc(5px - 1px)` (4px); the separator between spliced tokens was inserted in front of the page's own `-` | `calc(5px- 1px)`: no subtraction, the declaration invalid, `0px` and the inherited 16px |

The rule the three share: the substitution must know the difference between *a name it
cannot resolve* (fallback), *a name whose value is the guaranteed-invalid value* (fallback),
*an empty value* (substitutes nothing, and is a value), and *a cycle* (nothing for every
property in it, no fallback inside it). And it must not repair the page's own token stream
where it splices its own tokens in.

## The sixth trial: what a substitution may cost

The fifth page (`var5`, 1,281 lines) lost nothing, and the finding was **time**: fifty short
declarations that each name the one before it twice are 2^n characters at n levels, and this
branch went on doubling where the browser stops. Two causes, neither of them an answer:

| | was | now |
| :--- | :--- | :--- |
| the size of a substitution | no limit: 4 s at 20 doublings, 7 s at 21, 17 s at 22, nothing in 30 s at 24 | 2,097,151 characters is the limit (Chromium 158's), checked while the text is built; 20, 21 and 24 doublings are empty in a few milliseconds |
| a name resolved | once for every reference to it, so the work grew with the references rather than with the text | once per outermost substitution: 19 doublings 462 ms → 13 ms |

The limit is not a detail of this engine: a *computed* value is a value, and a page may ask
for one in fifty declarations.

## The lesson

Every cause here is a *layer* of the same read path: the value's text, the shorthand's
expansion, the custom property's own computed value, and the relative-size chain that
`resolved()` consults for `em`/`%`. Fixing the substitution alone moved 2,068 to 420 and
left the top three; the differential named each remaining shape, with counts, which is
what a differential of a hundred questions cannot do.

Recorded here so the next lane that meets a computed value holding source text asks first
what the *layer* is: the declaration's text, the block's expansion, or a helper reading the
block for a number.
