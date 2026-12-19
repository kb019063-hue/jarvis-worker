# 1211. A math function was folded only where a length normaliser saw it

Row `docs/tasks/847-calc-terms-keep-their-written-order.md` says that
`width: calc(10px + 2em)` reads back as written where jsdom 31 and Chromium 158
write `calc(2em + 10px)`. That half is long since mended: Phase 932's
`canonicalize_calc_folded` folds and sorts, and 43 readings on `main` `9cdd652`
(all of `cb` and `ca`, and 21 of `cd`) agree with Chromium 158 to the character.

What the row still holds is its subject matter, one door further in.
`canonicalize_calc_folded` is called from the normalisers that *are* typed —
`normalize_length` and its neighbours — and not from the ones that take a value
apart and put it back together again: a grid track list, `translate`, `rotate`,
`border-spacing`, `border-image-width`/`-outset`, the logical sizes, a position.
Those hand their text back as it was written, so the same `calc()` reads back
folded on `width` and unfolded inside `grid-template-columns`. On the page `cd`
(52 readings, Chromium 158 through `tools/watch/chrome.sh`, `main` `9cdd652` and
this head through `tools/watch/try.sh`) **19 of the 52 lines differ from the
browser on `main`**, and the difference is never anything else:

```
grid-template-columns calc(10px + 2em) 1fr => "calc(10px + 2em) 1fr"   (main)
                                             "calc(2em + 10px) 1fr"    (Chromium)
translate            calc(10px + 2em)      => "calc(10px + 2em)"       (main)
                                             "calc(2em + 10px)"        (Chromium)
```

The fix is not a list of the normalisers that need it — that list is the
reason the gap exists, and every property added later would miss it again. It
is one pass at the door every value goes through (`Block::store`): walk the
value, and for each `calc()`/`min()`/`max()`/`clamp()` it holds — innermost
first, so a nested call is folded before the one that holds it — ask
`canonicalize_calc_folded` for the folded text and use it when it says yes.
Everything the folder refuses keeps the text it had, which is what both
references do with those too, and the walk skips quoted strings and `url()`,
so a `content` string that spells `calc(10px + 2em)` and a `data:` URL are
untouched. A custom property is its text and is skipped whole.

Measured: `cd` **main 19 lines wrong, with it 9; mended 10, LOST 0** (by case
main 33 of 52 as the browser has them, with it 43). The page `ce` (9 readings —
`var()`, a custom property, a string, a `data:` URL, a nested `calc()`, a
`min()` list, an already-folded sum, and the sum both references refuse) goes
from **main 2 wrong to 0, mended 2, LOST 0**, which is the guard: nothing that
kept its text on `main` loses it here.

One thing the first head got wrong, found by Virel's independent trial (page
`p1211`, 108 lines: `main 52 -> with it 24; mended 34, LOST 6`) and mended
before the pull request went back to the queue: a declaration that holds an
unsubstituted `var()` or `env()` is kept **whole** as written, because its text
is not parsed until the substitution (CSS Variables 1 §3.1), so the `calc()`
beside the token must not be folded either. The pass now returns such a value
untouched, and the page `ch` (four `var()`/`env()` declarations and one plain
track list) answers `main 1 wrong, with it 0; mended 1, LOST 0`.

The nine lines of `cd` still differing are not this phase's, and three of them
are on `main` as they are here: `scale: calc(1 + 0.5)` (the folder refuses a
call that is only a number, where the browser writes `calc(1.5)`), the
`center`/`auto` second component Chromium fills into a position or size
(`background-position: 10px` is `10px center` in the browser and `10px` here on
both builds), and `z-index`/`order` with a `calc()`, which `main` refuses
outright — a regression of another lane's — and `shape-margin`/`mask-position`,
which are not properties here yet.
