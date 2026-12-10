# Finding 1012: what a custom property gives back

## What was measured

The fourteenth differential, `make diff-vars`: 200 pages, 25 questions, **2,981 graded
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

## The lesson

Every cause here is a *layer* of the same read path: the value's text, the shorthand's
expansion, the custom property's own computed value, and the relative-size chain that
`resolved()` consults for `em`/`%`. Fixing the substitution alone moved 2,068 to 420 and
left the top three; the differential named each remaining shape, with counts, which is
what a differential of a hundred questions cannot do.

Recorded here so the next lane that meets a computed value holding source text asks first
what the *layer* is: the declaration's text, the block's expansion, or a helper reading the
block for a number.
