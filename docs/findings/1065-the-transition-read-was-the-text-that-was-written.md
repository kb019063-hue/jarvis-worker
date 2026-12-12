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
