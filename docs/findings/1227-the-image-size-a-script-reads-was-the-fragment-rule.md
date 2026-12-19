# The used size an inline image reads back was refused by the fragment rule, and the margin of an image was never resolved

**Finding 1227.** Measured on Chromium 158 with `tools/watch/chrome.sh` and on this engine with
`build/litebird --run-script`, on `b04dd268`. The probes and their outputs are in `.scratch-1026/`
(`probe.js` to `probe4.js`, `page.html` to `page4.html`, `*.chrome` and `*.engine`). The phase doc has the
rule and the fix.

**What was wrong.** Two reads of `getComputedStyle` answered the declared text for an image where the browser
answers the used length:
- the `width` and `height` of an **inline** picture, which were `auto` or `50%` (`img width="30"` read `auto`,
  Chromium `30px`; a `width:50%` picture read `50%`, Chromium `100px`);
- the `margin-left` and `margin-right` of a picture with `auto` margins, which were `auto` (Chromium `80px` for
  a centred block, `0px` for an inline or floated one).

**Where it came from.** The used-size read is `used_content_size` in `src/js/DomStyleBindings.cpp`, and its
exclusion is the line `if (display == "inline" && element.layout_box_from_fragments()) return false;`. Both
the function and that line were added by **Phase 183** (`a42ec9bc`, 22 November 2026, "getComputedStyle width
and height are used values"), and so was the flag they test: `Element::union_layout_box` sets
`m_layout_from_fragments` for every box that a line assembles from fragments, and an inline picture is one of
them, because the line places it as an atomic inline. `git log -S` finds each string in that commit and in
no other. So the defect is that the 183 exclusion meant for a non-replaced inline element also takes an
inline replaced element, and nothing else in the engine marks the difference.

The margin is older. `git log -S` finds the computed margin reading as the declared value first in
**980da4af** (13 November 2026, "getComputedStyle: a cascade with specificity, initial values, computed
colours and lengths"). No commit since has answered a used margin, for a picture or for any box.

**Measured.** Before the fix, on `b04dd268`: `<img width="30">` reads `auto auto`; its rectangle 30 by 15;
`style="width:50%"` inline reads `50%`; a centred block picture reads `auto` for both margins, rectangle at 80.
After the fix, every value above equals Chromium 158 (see the phase doc). The rectangles were already right
before the fix: the layout was never the defect; the read-back was.

**What the finding does not say.** A flex item's picture with `auto` margins is laid out at `x=0` where
Chromium has `x=120`; that is a layout defect (the flex container does not centre it), with its own origin,
not measured to a commit here, and not fixed by this phase. A block `div` with `margin: 0 auto` reads `auto`
where Chromium reads `80px`: the same kind of read-back, for every box, which this phase does not change.
