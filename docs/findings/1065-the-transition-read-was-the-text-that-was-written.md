# Finding 1065 — the `transition` read was the text that was written

`getComputedStyle(el).getPropertyValue('transition')` answered the
declaration's own text. A shorthand is not a value the cascade carries: it
stands for its longhands, and the computed value of the shorthand is those
longhands' computed values put back together. Answering the text is right
only while nothing else has written one of them, and it was wrong in three
ways a page reaches at once.

```js
var el = document.getElementById('a');
el.style.setProperty('transition', 'width 1s');
el.style.setProperty('transition-duration', '2s');
// Chromium 158 · jsdom 31.0.0: "width 2s"
// here, before:                    "width 1s"
```

The longhand was written after the shorthand and outranks it. The shorthand
is not a stored value at all — it is `transition-property: width` and
`transition-duration: 2s`, and reading it composes them.

```js
el.style.cssText = 'transition-property: width, color; transition-duration: 1s, 2s';
getComputedStyle(el).getPropertyValue('transition');
// Chromium 158 · jsdom 31.0.0: "width 1s, color 2s"
// here, before:                    "all"
```

Five longhands that were never written together are a `transition` all the
same. The layer count is `transition-property`'s alone, and the other four
lists are read cyclically against it, so with no property list of its own the
single initial `all` makes a longer duration list write only its first entry:

```js
el.style.cssText = 'transition-duration: 1s, 2s, 3s';
getComputedStyle(el).getPropertyValue('transition');
// Chromium 158 · jsdom 31.0.0: "1s"
```

And the two longhands whose computed text is not the text written were echoed
as written:

| declared | computed, both references | here, before |
| --- | --- | --- |
| `transition: width 1500ms` | `width 1.5s` | `width 1500ms` |
| `transition: width 1.500s` | `width 1.5s` | `width 1.500s` |
| `transition: width 1s step-start` | `width 1s steps(1, start)` | `width 1s step-start` |
| `transition: width 1s step-end` | `width 1s steps(1)` | `width 1s step-end` |
| `transition: width 1s cubic-bezier( 0 , 0 , 1 , 1 )` | `width 1s cubic-bezier(0, 0, 1, 1)` | as written |
| `transition: width calc(1s + 500ms)` | `width 1.5s` | `width calc(1s + 500ms)` |

A computed time is written in seconds whatever unit it was written in; the
specified value keeps the unit. `step-start` and `step-end` are the `steps()`
they mean. A `calc()` over times is the time it means.

Two smaller things on the same road, both measured:

* A custom property's name is case-sensitive (CSS Variables 1 §2), so
  `transition: --XyZ 1s` keeps `--XyZ` in `transition-property` and in the
  shorthand, where `transition: WIDTH 1S` writes `width 1s`.
* `transition-property: none, all` is not a value. `none` is a
  `<single-transition-property>` and not an entry of a list (CSS Transitions 1
  §2.1), and both references refuse the declaration. `animation-name: none,
  spin` *is* a value (CSS Animations 1 §3) — the two lists take different
  grammars, and a reader that refuses `none` in both breaks animation.

The two computed-style rows this healed were already written down as debt:
`tests/computed/ledger.txt` held `case-0046 :: q0-e:transition` and
`case-0133 :: q3-e:transition`. Both answers agree now — on the merge with
`main` (96dec67), where the eleven `q:margin-top` rows above them had already
been healed — so both lines are deleted, and that ledger is empty: 2,646
graded answers and none of them a disagreement.

## A declaration holding a `var()`, and the two faults it hid

The Lander's page of 12 December found the place this change made worse, and
it is worth writing down because it is a fault of `main`'s that only a new
reader could see.

A shorthand that holds a `var()` cannot be taken apart when the declaration is
parsed: the token stream is not known to be a `transition` until the variable
is substituted, and substitution happens at computed-value time (CSS
Variables 1 §3). So the block keeps the declaration whole under `transition`
and writes no longhand beside it. On `main` the computed shorthand was then
the declaration's own text, `var()` and all, which read right; the five
computed longhands, which nothing had ever asked to recompose, answered `""`.

That is two faults cancelling in the one direction anybody looked. Read the
shorthand back from the longhands — which is the whole point of this row, and
what Chromium 158 does — and the cancellation stops: `transition: var(--t)`
answered `all`, the shorthand of five initial values.

The lesson is that echoing the written text is not a neutral fallback. It
agreed with the browser on exactly the case where the rest of the model was
missing, and it would have hidden the hole in `transition-property` and
`transition-duration` for as long as the echo stayed.

The mend is to do what the browser does, in the order the standard does it:
substitute, then take the shorthand apart. `--t: color 3s; transition:
var(--t)` computes to `color 3s` with `color` and `3s` beside it, and a
`var()` that does not resolve still makes the declaration invalid at
computed-value time, so `transition: var(--t)` alone stays `all`.

## The time that vanished, and what a lost zero means

`transition: opacity 0s linear 2s` computed here to `opacity linear 2s`. Both
references answer `opacity 0s linear 2s`, and the 40 answers the Lander's
`trans` page lost were all this one line, over six properties, two easings and
four ways of writing it.

The mends that came before this one all widened what the computed shorthand
says — layers, cyclic lists, seconds, `steps()` — and each of them was checked
against a reference by asking whether the text was equal. This one is the
first where the text was *shorter* and the shorter text was still a value of
the grammar, which is how it got past me: `opacity linear 2s` parses, so
nothing refused it, and a reader comparing only for equality would have had to
be looking at exactly this case.

That is the thing worth keeping. In a grammar where a time list is positional
and optional after the first, eliding a default is not a two-sided
simplification: `0s 2s` and `2s` are durations-and-delays in one reading and
duration-and-nothing in the other. A default may only be dropped when its
absence cannot be read as something else — and here the delay's presence is
precisely what makes the duration's absence ambiguous.
