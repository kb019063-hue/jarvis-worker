# Finding 781 — a pool nobody drew from is a decoration

**Severity:** no defect of its own. [Phase 781](../phases/781-three-computed-values-the-differential-can-ask.md)
put the three properties finding 751 had excluded back into the selector
differential's marker pool, which meant fixing three computed values in the engine
and one thing in the instrument. This records what was measured before each of the
four was touched, how the fix was made to fail before it was believed, and the two
defects of the same kind that were measured and left open.

Every reference value below was taken from the two engines the differential
grades against, through its own probes (`tools/selectors/diff_selectors.py`'s
`run_jsdom` and `run_chromium`): **jsdom 31.0.0** and **Chromium 158.0.0**. The
two agreed on every one of them, which is the condition this lane grades on.

## 1. The three, measured on both sides

One page, one `div` per declaration, `getComputedStyle` on each. The engine's
column is from `build/litebird --run-script` on the same page, before the fix.

| declaration | jsdom 31 | Chromium 158 | engine, before |
| :--- | :--- | :--- | :--- |
| `outline-width: 7px` (no style) | `7px` | `7px` | `0px` |
| `outline-style: none; outline-width: 7px` | `7px` | `7px` | `0px` |
| `outline-width: 7.4px; outline-style: solid` | `7px` | `7px` | `7px` |
| `outline-width: 0.4px` | `1px` | `1px` | `1px` |
| `outline-width: thin` / `medium` | `1px` / `3px` | `1px` / `3px` | `1px` / `0px` |
| `border-top-width: 7px` (no style) | `0px` | `0px` | `0px` |
| `border-top-width: 7.6px; border-top-style: solid` | `7px` | `7px` | `7px` |
| `inset-block-start: 7px` | `7px` | `7px` | `""` |
| `inset-block-start: 50%` | `50%` | `50%` | `""` |
| `inset-inline-start: -7px` | `-7px` | `-7px` | `""` |
| `inset-block: 1px 2px` (start / end) | `1px` / `2px` | `1px` / `2px` | `""` / `""` |
| `scroll-margin-top: 7px` / `-7px` | `7px` / `-7px` | `7px` / `-7px` | `""` |
| `scroll-margin: 1px 2px 3px 4px` | `1px 2px 3px 4px` | `1px 2px 3px 4px` | whole, no longhands |
| `scroll-padding-top: 10%` / initial | `10%` / `auto` | `10%` | `""` / `""` |

The first two rows are the whole of the `outline-width` finding, and they settle
the direction of it: **CSS UI 4 §2.1 says the computed value is `0` when the
outline style is `none`, the engine was doing exactly that, and both engines that
ship do not.** There is no reading of the spec text that makes the engine wrong
and the references right; there is a reading of *what the lane is for* that does.
The differential's oracle is what two shipping implementations agree on, so the
engine follows them, and `tests/dom-conformance/README.md` — which listed
`outline-width` as a place jsdom leaves the standard — now says why the property
is not there any more.

The border rows are the control: the rule that zeroes a width for a style nobody
drew is right for a border, and it had to be **narrowed** rather than deleted. A
suite that asserted only the outline would pass on a version that had thrown the
rule away.

The `inset-*` rows say what "the computed value" means for a logical property with
no writing mode but the horizontal one: the declaration's own length. Nothing is
resolved against a box — neither reference resolves a percentage, and neither maps
the logical longhand onto its physical partner *in that longhand* (see §5).

The `scroll-*` rows are the two shapes the property has: a margin may be negative
and a padding may not, a padding may be a length-percentage and a margin is a
length, and their initial values differ (`0px` against `auto`). Setting them
through `el.style` is a second instrument and agrees too — `scrollPaddingTop =
'-5px'` is refused by both references and by the engine, `scrollMarginTop = '-5px'`
is taken, and `el.style.scrollMargin = '1px 2px'` writes `scroll-margin: 1px 2px;`
with the four longhands `1px 2px 1px 2px` in all three.

## 2. The instrument: one property in the pool had never been drawn

`MARKER_POOL` was indexed in order — selector *i* was marked with
`MARKER_POOL[i]` — and a case draws `rng.randint(6, min(12, len(MARKER_POOL)))`
selectors. With thirteen properties and at most twelve selectors, the thirteenth
was unreachable, and `word-spacing` had been in the pool since Phase 751 without
one rule in one case ever carrying it:

```
main, 400 cases:  outlines about 0/12 selectors   word-spacing drawn 0 times
after Phase 781:  16 properties, each drawn 191 to 203 times, none left out
```

That is worse than a missing property, because the run *reported* the pool as
sixteen properties and graded nothing about two of them. It is the same failure
the lane exists to avoid, one level up: an instrument that cannot see a property
and does not know it.

The repair draws no number from `rng` — the mark for selector *i* in case *n* is
`MARKER_POOL[(n + i) % len(MARKER_POOL)]` — so the trees, the selector list and
the pairs are the same as the ones that produced Phase 773's numbers, and only
which rule carries which mark moves. `diff_selectors.py` then counts the draws and
prints them beside the run's other totals, and refuses the run if any pooled
property was left out. The census is not a comment: `--filter` is the only way
past it, and a filtered run says nothing about the pool.

## 3. The fix was made to fail first

The lane's rule is that a differential which cannot fail is a decoration, so each
of the three was shown to be *seen* — with the fix stashed and the engine rebuilt
from the branch's base, over the first 40 cases and the same corpus:

```
40 cases, 323 selectors, 563 questions, 1932 answers
  engine without the fix:  551 agree, 12 disagree, 12 cascade-drift selectors
  engine with the fix:     563 agree,  0 disagree,  0 cascade-drift selectors
```

The twelve failures are not a sample: they are **every selector in those 40 cases
that a rule carrying one of the three properties selected**, and nothing else on
the page moved.

```
case-0001  outline-width       *#e4
case-0007  scroll-margin-top   a.gamma
case-0009  scroll-margin-top   #e4:nth-last-child(2)
case-0013  scroll-margin-top   div *.gamma:last-child
case-0015  outline-width       section
case-0023  inset-block-start   div#e7, section:nth-last-child(2)
case-0024  scroll-margin-top   .odd[lang^=EN] [lang=EN]
case-0027  inset-block-start   .gamma:is(.beta, .gamma)
case-0028  outline-width       #e4:nth-of-type(2), section[title*=""] + div.odd div
case-0029  outline-width       .alpha, .gamma
case-0039  scroll-margin-top   span
case-0040  inset-block-start   div
```

Every one of them failed in the `styled` column — *which elements the cascade
marked* — and every one of them also appeared in the reference-free drift column,
which is the localisation finding 751 described: this is Litebird's cascade
denying what Litebird's matcher grants, not a matcher disagreeing with a browser.
Selectors whose rule matched no element agreed in both builds, which is the
expected half: a rule that marks nothing cannot be read wrong.

## 4. The run, whole

400 cases, seed 1, against jsdom 31.0.0 (nwsapi) and Blink, `make diff-selectors`:

```
5542 questions (3160 selectors, 1588 pair members, 794 pairs), 18992 answers:
    5542 agree, 0 disagree; 0 cases refused; not graded: 0
pairs: 794 asked, 686 with an element both rules selected; 0 disagree about which rule won
marks: 16 pooled properties, each drawn 191 to 203 times over the run, none left out
cascade drift: 0 selector(s), 0 of them on a selector the references could not grade
18/18 controls pass
```

The perturbed-page control is unchanged by any of this (`--mutation --no-self-test`,
240 cases, exit 0): 265 differences where the references agree and the engine does
not, all 265 reported; 137 pair differences that only the pair column can see, all
137 named as a wrong winner, 0 mislaid; the reference-free check names none of
them, and must name none.

## 5. Two more of the same kind, measured, left open

Both are outside the three properties, so each is a row of its own rather than a
drive-by fix, and neither is recorded as fixed anywhere:

* **A logical inset is also its physical one.** In both references,
  `inset-block-start: 7px` reads back `top: 7px` and `inset-inline-start: 3px`
  reads `left: 3px` — the logical longhand keeps its own value *and* the physical
  longhand is the mapped one. This engine stores the logical value and leaves
  `top`/`left` at `auto`. Nothing in the differential asks both of one element, so
  nothing grades it; the corpus would see it the day a pool asks `top`.
* **`column-rule-width` is still zeroed by its style.** `column-rule-width: 7px`
  with no `column-rule-style` reads `0px` here and `7px` in both references, which
  is the rule Phase 781 narrowed for `outline-width` and did not remove for the
  column rule. CSS Multi-column 1 §4 does say `0`; the references do not keep it,
  exactly as with the outline.

Not measured, and so not claimed: nothing here says what a *vertical* writing mode
does to these properties, because this engine has none and neither reference was
asked.
