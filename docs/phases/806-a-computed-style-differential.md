# Phase 806 — a computed-style differential: the same declarations, read back three ways

The engine had a differential for what a *selector* selects (Phases 733, 751,
773 and 781) and none for what a *declaration* computes to. Computed style is
the one place a page's CSS becomes an answer a script can read, and the two
places it was already measured are narrow: the DOM corpus asks jsdom seven
hand-written computed-style questions, and the selector differential reads
computed style only for the one marker property each rule carries. Everything
else was asserted in unit suites, one expectation at a time, by hand — which is
the shape of test that cannot tell you what the engine gets wrong, only that it
still gets one thing right after you changed it.

This phase is that missing oracle. One page holds a handful of elements, each
with one declaration of its own; one program asks `getComputedStyle` about every
element and the properties its declaration touches; the page and the program go
to Litebird, to jsdom's cssstyle and to Blink. A question is **graded only where
the two references agree with each other**, and nothing is recorded: there is no
expectation in the repository to re-record when a value changes, so the only
thing that can move is the ledger of answers that *stand*, which may only fall.

[Finding 806](../findings/806-what-three-implementations-answer.md) records the
measurements: what the two references agree about, what they do not, and the
eight causes behind the 193 answers this engine gives that both of them refuse.

## What is asked

`tools/computed/corpus.py` holds the vocabulary: 117 properties and 711
questions, each one a declaration (`margin-top: 7px`, `border: 2px solid red`,
`display: inline flow-root`, `transition: opacity 1s`, `all: initial`,
`margin-top: var(--x)`) and the properties to read back after it — the
declaration itself, the longhands a shorthand expands into, and for a logical
property the physical one it computes. A case draws six to ten of them with a
seeded generator, so a case is a page of independent questions and the corpus is
200 of those pages.

Every case carries two canaries: one element with `margin-top: 7px` that all
three must read as `7px`, and one element nobody declared anything about, which
must read `0px`. A case whose canary any implementation reads wrong is
**refused**, not graded: an instrument that cannot see the simplest value on the
page sees nothing, and grading the rest of it would blame the engine for the
harness.

```
python3 tools/computed/corpus.py --vocabulary
questions  711
properties 117
answers    983 at most in one page
```

## The first run

```
make diff-computed
200 cases, 2646 graded answers, 36 excluded, 193 disagreements, 0 unanswered, 0 refusals
ledger    193 line(s); 193 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

Eighteen seconds, no network after the references are installed. The 36 excluded
questions are ones the two references answer differently — a percentage length, a
`cm`, a shorthand's serialisation — and they are excluded rather than graded
because two implementations that disagree define no expectation to hold a third
to. The finding lists them.

The 193 disagreements are 20 properties from eight causes, and each cause is a
task row of its own; nothing here is fixed by this phase, because a lane that
also fixes what it finds cannot be read as a measurement of what it found.

| cause | answers | one example | refs | engine |
| :--- | ---: | :--- | :--- | :--- |
| a logical margin or padding computes no physical partner | 84 | `margin-block-start: 12pt`, ask `margin-top` | `16px` | `0px` |
| three shorthands expand to nothing: `transition`, `place-items`, `background` | 33 | `transition: opacity 1s`, ask `transition-duration` | `1s` | *(empty)* |
| `all` resets nothing | 20 | `all: unset`, ask `margin-top` | `0px` | `5px` |
| a zero length is read back `0`, not `0px` | 17 | `perspective: 0` | `0px` | `0` |
| two keywords are echoed as written | 12 | `text-rendering: geometricPrecision` | `geometricprecision` | `geometricPrecision` |
| `var()` is answered as the text that was written | 11 | `margin-top: var(--nope, 3px)` | `3px` | `var(--nope, 3px)` |
| `display`'s inline-`*` keywords read `block` | 9 | `display: inline flex` | `inline-flex` | `block` |
| `text-decoration` expands too far | 7 | `text-decoration: none` | `none` | `none solid rgb(0, 0, 0)` |

Two of the eight are the same defect Phase 789 and Phase 790 were opened for —
the logical property with no physical partner, and a width read back `0` where
both references read `0px` — reached this time on margins and paddings instead of
insets, by a lane that was not looking for them. That is the argument for the
lane in one sentence: three of the eight were already known, and five were not.

## The controls

Eleven judgements in `--self-test`, made on answers written by hand so a red
control is never a browser: agreement reads as agreement; a different answer is a
failure named by its case, element and property; a question the two references
disagree on is excluded instead of graded; a silence is not a disagreement and
the ledger cannot hold one; a reference that went quiet refuses the case; a
canary read wrong refuses it too; the ledger round-trips, passes what it holds,
fails a new disagreement, and fails a line whose answer has started agreeing.

The end-to-end half is `--mutation`: one declaration of the first question of
each case is moved to another value its property accepts *on the page the engine
sees*, while the references read the page as written. Every answer whose engine
value moved must be reported unless it happens to be the value the references
gave, and no answer the move did not touch may change its report.

```
make diff-computed-mutation
mutation  173 case(s) perturbed; the engine's answer moved in 170, and 3 case(s)
          moved nothing (a property it does not read)
ok: every answer the move touched was reported, and nothing else was
```

The three that moved nothing are the interesting number: they are cases whose
first question asks about a property this engine never stores, so a new value for
it changes no answer — which is a fact about the engine the control reports
instead of hiding.

## What it is not

- No `el.style` writes: the lane asks about declarations in a page, not about
  what a setter stores. Phase 781 measured the setter's side.
- No pseudo-elements, and no `::before`/`::after` computed style.
- No value that needs a layout: a percentage length, a viewport unit, an `ex` or
  a `ch`, a `transform` matrix. The DOM corpus and the layout lane measure the
  first two, and the references disagree about the rest (finding 806).
- No `var()` in the references' favour where they themselves differ: an
  unresolved `var()` is graded only because both references substitute it, which
  is exactly what the engine does not do.

## Where it runs

`make diff-computed` (the lane, against the ledger), `make diff-computed-write`
(writes the ledger from a run — and a person reads what it wrote),
`make diff-computed-mutation` (the control), `make computed-selftest`. CI's job
`computed-style-differential` runs the four in that order, after the selector
job, with the same two pinned references.

The corpus is 200 cases at seed 1. A different seed is a different corpus and a
ledger to go with it; the seed is pinned in the tool's default and the count in
the Makefile's arguments, and the ledger's header records the summary the run
that wrote it printed.
