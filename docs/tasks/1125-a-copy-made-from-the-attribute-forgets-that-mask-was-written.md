# A `mask` of more layers than its `mask-image` has: the attribute writes the two longhands, and a copy made from it reads `mask` as empty

**Done in Phase 1200** ([finding 1200](../findings/1200-the-attribute-is-the-declaration-set.md),
[pull request #1200](https://github.com/kb019063-hue/jarvis-worker/pull/1200)).
Where the shorthand's text does not read back, the inline writer writes the
shorthand and after it the longhand that differs (`mask: none, none;
mask-image: none;`), which reads back into the same two longhands and the
mark, so the copy reads `mask` as the browser does.

**Still open:** nothing. The row's title stands open in `AGENTS.md` only
because that file is over its 80,000-byte budget, which `check_docs.py` fails
a pull request for growing; a landing session strikes it when the pull request
lands.


**A loss of #1100's own, written down** (`docs/rules/landing.md`, "A
loss of its own, written down"; Snipe's pull request, landed at
`ab25721` in the watch of 15 December 2026, #1125).

```js
var d = document.createElement('div');
d.style.mask = 'none, none';
d.style.maskImage = 'none';
d.style.mask;                       // "none, none" here and in Chromium 158
d.getAttribute('style');            // Chromium 158: "mask: none, none;"
                                    // here: "mask-image: none; mask-repeat: repeat, repeat;"
d.cloneNode(false).style.mask;      // Chromium 158: "none, none"; here since #1100: ""
```

Before #1100 `main` wrote `mask: none, none; mask-image: none;` and
answered the copy's `mask` with the text of the first declaration, as
the browser does. #1100 keeps a mark where a `mask` was written and
writes the shorthand only when its text reads back into the same two
longhands; here it does not (the text `none, none` would read back as
two images), so the attribute gets the two longhands and no mark, and
what is made from that text (a copy, the same text set on another
element) no longer knows that a `mask` was written.

The reason is in #1100's finding
(`docs/findings/1100-a-shorthands-text-is-only-what-reads-back.md`):
"Chromium's text keeps the padding and drops the longhand its cascade
still holds, which an attribute that *is* the declaration set cannot
afford."

The counts, at `ab25721` on `main` `808034d`: over the three pages of
the trial (`mm`, `mk`, Junco's `mask`) 16,487 lines, 5,583 mended, 15
lost. 13 of the 15 are `main`'s own and have their rows
(`1125-a-mask-image-that-is-no-image-is-kept`,
`1125-webkit-mask-is-not-known-as-masks-other-name`). These 2 are
#1100's: the line `a clone: mask` of the row `mask=none, none;
maskImage=none`, which the page counts once for each of its two values.
The page and its script are in the note of 15 December in #1100 that
says it holds.

