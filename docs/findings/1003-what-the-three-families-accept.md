# What the three families accept

**What the three families accept.** jsdom 31.0.0 and Chromium 158.0 were measured field by
field on `transform`, `transition` and `animation` and every longhand of the two families —
one hundred and thirty-eight fields, bad values among the good (`7px`, bare `1`, `-1s`,
`bogus`, `bogus()`, `frames(2)`, a five-argument `matrix()`, a space-separated `translate()`),
ten of the shapes through `setProperty`, `cssText`, the `style` attribute and the camel
accessor and the rest through `setProperty`. The two agree on every graded field but fifteen,
and what they share is this:

**A value is checked against the grammar of its property, and an accepted value is written
back in the grammar's canonical text.**

- **`transform` is a `<transform-function>` list or `none`** (CSS Transforms 1 §3). A function
  is one of the standard table with the right number of arguments of the right kinds:
  `translate()` takes lengths and percentages, `translateZ()` and `perspective()` a length,
  `rotate()` and `skew()` angles, `matrix()` six numbers, `matrix3d()` sixteen, `rotate3d()`
  three numbers and an angle. Arguments are comma-separated; `translate(10px 5px)` is not a
  `translate()`. A function name keeps its camel case (`translateX(10px)`).
- **`transition` is a `<single-transition>` list** (CSS Transitions 1 §2), and a list is taken:
  `transition: color 1s, opacity 2s` sets the five longhands with one comma slot per item and
  reads back `color 1s, opacity 2s`. Each item is at most two times — the first nonnegative one
  is the duration and a negative one can only be the delay, so `all 1s -2s` reads `1s -2s` —
  one easing function, one `normal` or `allow-discrete`, and a property name or `none`. An item
  reads back with the property left out when it is `all` and a time or easing left out when it
  is the default: `all 1s` is `1s`, `none 1s` is `none 1s`, `all` is `all`.
- **`animation` is a `<single-animation>` list** (CSS Animations 1 §3): at most two times, and
  one each of the easing function, iteration count, direction, fill mode, play state and
  keyframes name. What an accepted shorthand reads back as is not part of what the two share —
  one writes `1s spin` and counts thirteen entries, the other spells every default out and
  counts eleven — so only the verdicts are graded there.
- **Each longhand takes the part it names.** `<time>` for the durations and delays, nonnegative
  for the durations: `transition-duration: 1` and `: -1s` are dropped where
  `transition-delay: -1s` is taken, `1S` is `1s`, `2.5s` stays `2.5s`. A comma list of custom
  idents for `transition-property` and `animation-name` — `7px` and `bogus()` are dropped,
  `bogus` is taken (a keyframes or property name may be any ident), and the keyframes name
  keeps its case where a property name does not. An escaped identifier is an identifier and
  keeps its source: `animation-name: \31 23` is taken and written back with its escape, the
  way Phase 993 reads it. The easing-function list for the two timing
  functions: `frames(2)` and `cubic-bezier(0.1, 0.2, 0.3)` are dropped, `steps(n, end)` writes
  `steps(n)` — the end position is the default and both drop it — `steps(n, start)` keeps its
  position, and a number argument keeps the text it was written with. `infinite` or a
  nonnegative number for the iteration count: `-1` and `7px` are dropped, `1e3` is written
  `1000`. And the keyword lists of direction, fill mode and play state.
- **A `var()` keeps its value as written** and its longhands read `''`, as before — but the
  covered longhands are what `length` and `item()` list: five for a `transition`, each of them
  `''`, while cssText writes the shorthand and `getPropertyValue('transition')` the written
  text. The routed `-webkit-` spellings fail and read exactly as the base names do.
- **A lone token of a `transition` goes to its own slot first.** An easing keyword is the
  easing, so `transition: ease` — everything the default — reads `all` and `transition: linear`
  reads `linear`; `normal` is the behavior and reads `all`; only what neither takes is the
  property name, so `transition: bogus` reads `bogus`. And `animation-duration` takes `auto`
  beside its times, alone (`auto`) or in a list (`auto, 1s`), where every other time longhand
  drops it.

**What the two do not share is named and not held against either side**: the accepted
`animation` shorthand's text and its `length`; `transition-property: all, none` (jsdom takes
it, Chromium refuses); `animation-name: "str"`; the `step-start` keyword (jsdom writes
`steps(1, start)`); `linear(0, 1)` (Chromium writes `linear(0 0%, 1 100%)`); and how many
entries one comma item of `animation-delay` counts — that one is graded on its value alone.

The measurement this row moved:

```
before   138 fields, 123 graded answers, 15 excluded, 43 disagreements
after    138 fields, 123 graded answers, 15 excluded,  0 disagreements
```

## The declarations a review named

A second review -- Chromium 158 against main, 558 declaration cases at three
doors (the style attribute, `setProperty`, and a stylesheet rule) -- named
four declarations this grammar dropped and both references keep, at every
door: `transform: rotate(0)`, a bare zero angle; `transition-duration:
calc(1s + 1s)` and `animation-duration: calc(2s + 1s)`, math times; and
`animation-name: "a b"`, a string keyframes name. The one line each loss
cost was `getPropertyPriority`: main answered `important`, and this grammar
answered the empty string, because it dropped the declaration. (Their value
text was already different from Chromium on main; the priority answer was
the previously correct one.)

All four are kept now, kept as themselves. A bare zero angle is the zero
angle -- `rotate(0)` reads `rotate(0deg)`, the text both references write,
and a bare zero length in a transform is `0px` -- while a bare nonzero
number is still not an angle. A math time in a `<time>` slot, `calc()`,
`min()`, `max()` or `clamp()` over times and never over a length
(`calc(2px)` is refused), reads its folded form: `calc(1s + 1s)` is
`calc(2s)` and `min(1s, 2s)` is `calc(1s)`, the fold Phase 932 measured for
lengths, now folding times in their own space (`1s + 500ms` is `1.5s`). A
string keyframes name is the nonempty string it spells -- the empty string
is refused, and a property name stays an identifier only -- and its text is
the REFSDIFF named above, so what stays graded on it is its priority.

Wider again, 37 cases against both references: every answer the two agree
on is the answer here, the priority answers with it.

## What the notes named next

The review notes named what a further page would ask, and each is answered
where the two references agree. `perspective()` takes a length that cannot
be less than nothing (`perspective(-1px)` is refused where `translate(-1px)`
is taken) while its `calc()` is taken on trust like every length calc
(`perspective(calc(-1px))` is kept). An angle slot takes the math functions
too, and they fold the way both references write them: `rotate(calc(2deg +
2deg))` is `rotate(calc(4deg))`, `rotate(calc(1rad))` is
`rotate(calc(57.2958deg))` -- angles folding in deg, as times fold in s --
and `rotate(min(1deg, 2deg))` is `rotate(calc(1deg))`. A comma separates
min()/max()/clamp() arguments and nothing else (`calc(1s, 2s)` is refused),
and a math value must carry its dimension (`calc(2)` is refused in a time
slot and in an angle slot alike). In a transform argument a length calc
folds too -- `translate(calc(2px + 5%))` reads `translate(calc(5% + 2px))`,
the one the review's first page listed as a difference of main. A string
name's escape resolves to the content it spells (`"a\31 b"` names `a1b`),
the way Phase 993 reads an escaped identifier, and the read-back is the
canonical double-quoted string of that content.

Of the differences the first page listed and did not grade, this leaves the
two the references disagree on between themselves -- the `linear(0, 1)`
serialisation and the accepted `animation` shorthand's text -- and the
computed longhand answers of the second page, which were wrong on main too
and are a computed-value question, not this row's grammar.
