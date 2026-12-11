# Phase 1003 — a transition, animation or transform value is checked against its grammar

The row behind this is the parity promise of Phase 962: the vendor-prefix alias
table routes `-webkit-transform`, the `-webkit-transition` family and the
`-webkit-animation` family to their base names, so a bad value must fail the
same way for either spelling — and measuring "the same way" showed the base
spellings themselves stored values both references refuse. This closes the row.

## The rule

A value of the three families is checked against the grammar both jsdom 31.0.0
and Chromium 158.0 hold it to, and an accepted value reads back the way both
write it. One hundred and thirty-eight value fields were measured — the three
shorthands and their longhands, bad values among the good, ten of them at every
write path there is (`setProperty`, `cssText`, the `style` attribute and the
camel accessor) — and the two references agree on every field but fifteen.

| written | both references | this engine, before |
| :--- | :--- | :--- |
| `transform: 7px` | dropped | `7px` |
| `transform: translate()`, `bogus(1px)`, `calc(2px)`, `translate(10px 5px)`, `matrix(1, 0, 0, 1, 0)`, `translate(10px) 7px` | dropped | kept |
| `transition: color 1s, opacity 2s` | `color 1s, opacity 2s`, five longhands | dropped — a comma list was refused |
| `transition: all 1s` | `1s`, five longhands | `1s` (already so) |
| `transition: 7px`, `1s 2s 3s`, `all 1s bogus` | dropped | kept, and `7px` even grew four longhands |
| `transition-duration: 1`, `-1s`, `7px` | dropped | kept |
| `transition-delay: 7px`, `1` | dropped | kept |
| `transition-timing-function: frames(2)`, `bogus`, `cubic-bezier(0.1, 0.2, 0.3)` | dropped | kept |
| `transition-timing-function: steps(2, end)` | `steps(2)` | `steps(2, end)` |
| `animation: 7px`, `spin 1s 2s 3s 4s 5s 6s`, `7px spin`, `spin 1s bogus` | dropped | kept |
| `animation-name: bogus()`, `7px` | dropped | kept |
| `animation-duration: 1`, `-1s`; `animation-delay: 1`, `7px` | dropped | kept |
| `animation-iteration-count: -1`, `7px` | dropped | kept |
| `animation-iteration-count: 1e3` | `1000` | `1e3` |
| `animation-direction: bogus`, `animation-fill-mode: bogus`, `animation-play-state: bogus` | dropped | kept |
| `transition: 1s var(--x)` | `1s var(--x)`, five longhands listed, each `''` | one entry listed |

## What the work is

1. **A grammar for `transform`** — `none`, a `var()` kept as written, or a
   `<transform-function>` list: a function of the standard table with the right
   number of arguments of the right kinds (`translate()` lengths and
   percentages, `translateZ()` and `perspective()` a length, `rotate()` and
   `skew()` angles, `matrix()` six numbers, `matrix3d()` sixteen).
2. **A grammar for `transition`** — the `<single-transition>` list. Each item
   takes at most two times (the first nonnegative is the duration, a negative
   one can only be the delay), one easing function, one `normal` or
   `allow-discrete`, and a property name or `none`; the list expands into one
   longhand entry per slot per item, comma-joined, and the shorthand reads back
   one assembled item per comma slot, the property left out when it is `all`
   and a time or easing left out when it is the default.
3. **A grammar for `animation`** — the `<single-animation>` list: at most two
   times and one of each of the easing function, iteration count, direction,
   fill mode, play state and keyframes name.
4. **A grammar for the longhands** — `<time>` for the durations and delays
   (nonnegative for the durations), `<custom-ident>` lists for the property and
   the keyframes name (the name keeps its case, a property name does not), the
   easing-function list, `infinite` or a nonnegative number for the iteration
   count, and the keyword lists of direction, fill mode and play state. The
   easing function writes `steps(n)` where `steps(n, end)` was written — the
   end position is the default and both references drop it — and keeps the
   text a number argument was written with, the way a calc() does.
5. **The var() listing** — a value carrying `var()` stays whole under the
   shorthand's name as before, but its covered longhands are what `length` and
   `item()` list, as both references do: five for a `transition`, each reading
   `''`, and cssText still writes the shorthand.

A lone token of a `transition` item routes to its own slot before the
property slot: `transition: ease` is the default easing and reads `all`,
`transition: normal` is the default behavior and reads `all`, `transition:
linear` reads `linear`, and only what none of them takes is a property name
(`transition: bogus` reads `bogus`). And `animation-duration` takes `auto`
beside its times — the scroll-driven form both references keep — where
`animation-delay: auto` is dropped. An escaped identifier is an identifier and
keeps its source, as Phase 993 reads it.

What the two references disagree on is not held against the engine: the
accepted `animation` shorthand's text and its `length`, `transition-property:
all, none`, `animation-name: "str"`, the `step-start` keyword, `linear(0, 1)`,
and how many entries one comma item of `animation-delay` counts. The routed
`-webkit-` spellings fail and read exactly as the base names do.

`make test` passes all 962 engine suites and the 114 cross-origin checks.
The measured-answer lanes stay exact at their recorded counts --
`diff-computed` 21, `diff-style-api` 15, `diff-values` 200 --
`diff-selectors` finds no disagreement, and `make reftests` records exactly
its 140 pairs: nothing this changes was painted.

A second review (Chromium 158 against main) named four declarations this
grammar dropped and both references keep, at three doors each -- `transform:
rotate(0)`, `transition-duration: calc(1s + 1s)`, `animation-name: "a b"`,
`animation-duration: calc(2s + 1s)` -- and the one line each loss cost,
`getPropertyPriority`. All four are kept now: a bare zero angle reads `0deg`
(and a bare zero length `0px` in a transform), a math time reads the folded
form both references write (the fold Phase 932 measured for lengths, now
folding times in their own space), and a string keyframes name is the
nonempty string it spells. Wider again, 37 cases: every answer the two
references agree on is the answer here.

What the review notes named next is answered too: a perspective length is
not negative (while its calc() is taken on trust), an angle slot takes the
math functions its dimension folds (`rotate(calc(1rad))` reads
`rotate(calc(57.2958deg))`, angles folding in deg as times fold in s), a
comma only separates min()/max()/clamp() arguments (`calc(1s, 2s)` is
refused), a math value must carry its dimension (`calc(2)` is refused), a
transform argument's length calc folds (`translate(calc(2px + 5%))` reads
`translate(calc(5% + 2px))`), and a string name's escape resolves to the
content it spells. The pages wider, 37 cases then 36, find no answer
wrong where the two references agree.
