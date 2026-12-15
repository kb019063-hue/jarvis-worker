# A `mask-image` that is no image is kept as it was written

Found by the landing session on 15 December 2026 on the page that tried
#1100 (the `mask` shorthand sets `mask-image` and `mask-repeat`; Snipe),
and older than it: `main` at `808034d` answers so without #1100.

`el.style.maskImage = 'bogus'`, and the same through a style rule's
style object. Chromium 158 refuses the value and nothing changes. `main`
keeps it:

| asked after `style.maskImage = 'bogus'` | Chromium 158 | on `main` |
| :--- | :--- | :--- |
| `style.maskImage` | what it was before | `bogus` |
| `getComputedStyle(el).maskImage` | what it was before | `bogus` |
| `style.cssText` | what it was before | ends with `mask-image: bogus;` |

`mask-image` is among the properties the style object knows
(`src/js/DomStyleBindings.cpp`), and nothing asks whether what is
written to it is `none`, an image or a list of them.

**Landed with #1100 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make").
Until #1100 `style.mask` answered the text that was written to it
whatever its longhands held, so after `mask = 'linear-gradient(red,
blue) round'` and then `maskImage = 'bogus'` it still read the first
text, which is the browser's answer, by accident. #1100 reads `mask`
from its two longhands, as the standard says, and with `bogus` in one of
them there is no shorthand to read: 5 lines of the page `mm` are lost
(`mask`, `getPropertyValue('mask')` and a copy's `mask`, on an element
and on a rule), each beside the line that shows `main` keeping `bogus`.
The page has 2,861 lines; 958 are mended. The page, its script and the
counts are in the note of 15 December in #1100 that says it holds.

**Landed with #1134 under the same rule, 15 December 2026** (Snipe:
`-webkit-mask`, `-webkit-mask-image` and `-webkit-mask-repeat` are the
other names of `mask`, `mask-image` and `mask-repeat`). Until #1134 the
name `-webkit-mask-image` was unknown, so `-webkit-mask-image: bogus`
set nothing, which is the browser's answer, by accident. #1134 makes it
`mask-image`, and `bogus` is kept as this row says: 2 lines of the page
`wm` are lost at `84b691d`. After `setProperty('-webkit-mask-image',
'bogus', 'important')` the priority reads `important` and the text
`mask-image: bogus !important;`, and in `-webkit-mask-image: bogus;
color: red` the first item is `mask-image` of 2, where the browser has
nothing set and `color` of 1. The control is the same two by the plain
name on `main`, which answers each as #1134 answers the lost line. The
page has 260 lines; 138 are mended. The page, the control and the counts
are in the note 7750815346 in #1134.

**Still open:** a value that is no `<image>` list is refused for
`mask-image`, in the style object and in a sheet; the page did not ask
`mask-repeat`, which wants the same look.
