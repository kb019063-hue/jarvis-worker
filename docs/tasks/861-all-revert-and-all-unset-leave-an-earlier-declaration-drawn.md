# `all: revert` and `all: unset` leave an earlier `font-size`, `color` or `background-color` of the same rule drawn

**Done in Phase 893.** The `all` now reaches the three properties the cascade loop skips, so what is read back and what is drawn agree. See [the phase](../phases/893-all-revert-reaches-the-user-agent-sheet.md). In one rule, a declaration that is followed by `all: revert`
or `all: unset` is undone for `getComputedStyle` and not for layout and
paint: the two read different cascades (`src/js/DomStyleBindings.cpp` and
`src/css/StyleResolver.cpp`), and since Phase 817 only the first undoes it.
`all: initial` is right in both. Measured on `main` at `ddf2c69`, 6 December
2026, by the landing session, each rule on a `div` of its own:

| the rule | `getComputedStyle` | laid out and painted |
| :--- | :--- | :--- |
| `font-size: 30px; all: revert` | `16px` | a line 38px high, which is 30px type |
| `font-size: 30px; all: unset` | `16px` | 38px high |
| `font-size: 30px; all: initial` | `16px` | 20px high: right |
| `color: rgb(200,0,0); all: revert` | `rgb(0, 0, 0)` | text `#c80000` |
| `color: rgb(200,0,0); all: unset` | `rgb(0, 0, 0)` | text `#c80000` |
| `color: rgb(200,0,0); all: initial` | `rgb(0, 0, 0)` | text `#000000`: right |
| `background-color: rgb(0,200,0); all: revert` | `rgba(0, 0, 0, 0)` | a rectangle `#00c800` |
| `border: 5px solid; padding: 10px; all: revert` | `0px` and `0px` | 20px high: right |
| `style="font-size:30px;all:revert"` | `16px` | 38px high |

`all` is a shorthand for every property but `direction`, `unicode-bidi` and
the custom ones, and in one block the later declaration wins: the box is
16px type, in the inherited colour, on no background, whichever of the three
keywords it is. Before Phase 817 `all` was read by neither cascade, so the
two agreed, both wrong; what is drawn has not changed, and what is read back
is now right. A script that measures by `getComputedStyle` is told of a box
that is not the one on the page.

How it was seen:

```
printf '<!doctype html><style>#h{font-size:30px;all:revert} #k{color:rgb(200,0,0);all:unset}</style><div id=h>hhh</div><div id=k>kkk</div>' > /tmp/all.html
printf 'for (const id of ["h","k"]) { const e = document.getElementById(id), c = getComputedStyle(e); console.log(id, c.fontSize, c.color, e.getBoundingClientRect().height); }' > /tmp/all.js
build/litebird --run-script /tmp/all.js /tmp/all.html     # h 16px rgb(0, 0, 0) 37.5; k 16px rgb(0, 0, 0) 20
build/litebird --dump-paint /tmp/all.html                 # "kkk" Color: #c80000
```

## Files

`src/css/StyleResolver.cpp` (what `all` does with `revert` and `unset` in
the cascade that layout and paint read: which properties it reaches, and
whether it reaches a declaration earlier in the same block),
`include/litebird/css/StyleResolver.hpp`, a suite of its own. Not
`src/js/DomStyleBindings.cpp`, which is right here.

## Described in

CSS Cascading and Inheritance 4 §3.2 (`all`), §7.3 (`unset`, `revert`);
Phase 817 (`docs/phases/`), whose pull request was merged with no watch on;
the note of 6 December in #817.
