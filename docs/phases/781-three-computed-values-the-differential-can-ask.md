# Phase 781 — three computed values the selector differential can now ask

[Phase 751](751-the-selector-differential-asks-its-engines-second-matcher.md)
measured thirteen candidate marker properties for the selector differential and
dropped three, because on 64, 40 and 22 selectors of the 400-case corpus this
engine did not read them back the way jsdom and Blink did. The differential was
not asking about values; it used one property per selector to make "the cascade
marks this element" readable, and a property the three implementations disagree
about is a property that turns a selector question into a value question. That is
why the pool is "what the corpus measured", not what looks inert.

But the three were the interesting half of the measurement. `outline-width`,
`scroll-margin-top` and `inset-block-start` are the class of defect the lane
exists to find — two implementations that ship agreeing with each other and not
with this engine — and the differential found them while it was being built to
ask about something else. [This task](../tasks/781-the-three-computed-values-the-differential-could-not-use.md)
fixes the three and then uses the differential as the proof.

## What each one was

**`outline-width` was zeroed for a style nobody drew, and the spec agrees with
that and the browsers do not.** CSS UI 4 §2.1: computed value `0` when
`outline-style` is `none`. jsdom 31 answers `7px` for `outline-width: 7px` with no
style at all, and so does Chromium 158 — and `0px` for `border-top-width: 7px`,
which is the same rule where it does apply. The engine followed the spec text and
was, by this lane's only usable oracle, wrong. The `-width` branch of the
computed-value code is now about borders and column rules; an outline's width is
rounded to whole pixels and never zeroed (7.4px reads `7px`, 0.4px reads `1px`,
`thin`/`medium`/`thick` read `1px`/`3px`/`5px`, all as both references answer).
[`tests/dom-conformance/README.md`](../../tests/dom-conformance/README.md) had the
property listed as a place jsdom leaves the standard; it now records why it is not
there.

**The logical insets were stored nowhere.** `inset-block-start: 7px` read `""`.
The honest minimum for an engine with one writing mode is not to translate them
into layout — it is to read them back as they were declared, which is exactly what
both references do: `7px`, `50%`, `-7px`, `auto`, and the two shorthands expanding
into their pairs. The physical `top`/`left` are a separate question, measured
below and left open.

**`scroll-margin`/`scroll-padding` were consumed and dropped.** The resolver's
declaration parser says "no renderer support yet" and stores nothing; the CSSOM
had the shorthands in its property list and no longhands, so `scroll-margin: 1px
2px 3px 4px` was stored whole and `scroll-margin-top` answered `""`. They now
carry initial values (`0px` and `auto`), expand from the shorthands, collapse when
they read back, refuse a negative length for a padding and take one for a margin,
and are known to `el.style` as both references know them.

## The instrument had to be repaired first

The three could not simply be appended to `MARKER_POOL`: a case draws at most
twelve selectors and the pool was indexed in order, so every property past the
twelfth was unreachable, and had been since Phase 751. `word-spacing` was in the
pool and had never marked a single rule. Appending the three would have added
three more decorations and a run that reported agreement about properties it never
asked.

So the mark for selector *i* of case *n* is now `MARKER_POOL[(n + i) % len(MARKER_POOL)]`,
which draws no number from the generator's stream — the trees, the selector list
and the pairs of a given seed are the ones Phase 773's numbers came from; only
which rule carries which mark moves. And the run counts the draws:

```
marks: 16 pooled properties, each drawn 191 to 203 times over the run, none left out
```

with a refusal instead of a line when a pooled property was left out (`--filter`
aside, which is not a run that says anything about the pool).

## The proof, two ways

A unit suite — `tests/suites/781-three-values-the-differential-could-not-ask.cpp`
— asserts every value in the table of [finding 781](../findings/781-a-pool-nobody-drew-from-is-a-decoration.md),
each of them taken from jsdom 31.0.0 and Chromium 158.0.0 through the
differential's own probes and not from the specification, with a border beside
each outline and a child beside each inheriting-looking property as controls. And
the differential, run whole:

```
$ make diff-selectors
18/18 controls pass
Selector differential — 400 cases, 3160 selectors and 794 pairs asked, against jsdom 31.0.0 (nwsapi) and Blink
  5542 questions (3160 selectors, 1588 pair members, 794 pairs), 18992 answers: 5542 agree, 0 disagree;
      0 cases refused; not graded: 0
  pairs: 794 asked, 686 of them with an element both rules selected; 0 disagree about which rule won
  marks: 16 pooled properties, each drawn 191 to 203 times over the run, none left out
  cascade drift: 0 selector(s), 0 of them on a selector the references could not grade
```

The same 400 cases, the same questions and the same answer count as the run that
merged Phase 773 — the pool grew, the corpus did not.

**It was made to fail before it was believed.** With the fix stashed and the
engine rebuilt from this branch's base, the first 40 cases give `551 agree, 12
disagree` and 12 drift selectors; with the fix, `563 agree, 0 disagree`. The
twelve are exactly the selectors in those cases that a rule carrying one of the
three properties selected — four each, and nothing else on any page moved. The
perturbed-page control is unchanged (`--mutation --no-self-test`, 240 cases, exit
0: 265 differences all reported, 137 winner differences all named, 0 mislaid).

## What is still open

Two defects of the same kind were measured and left alone, each as a row of its
own: the references map a logical inset onto the physical computed value as well
(`inset-block-start: 7px` reads `top: 7px`), which this engine does not; and
`column-rule-width` is still zeroed by a `column-rule-style` of `none`, which both
references do not do. Nothing was measured about a vertical writing mode, because
the engine has none.

The value questions the pair lane named are now four rather than six: what is left
of finding 751's exclusions is the four `border-*-width`, which agree in all three
implementations and stay out for that reason.
