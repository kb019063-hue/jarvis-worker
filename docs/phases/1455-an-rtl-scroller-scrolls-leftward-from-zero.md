# Phase 1455: An RTL scroller scrolls leftward from zero

Roadmap Wave 3 row 19 (*`overflow: auto` actually scrolls, `position: sticky`
robustness*), the part Phase [1408](1408-a-sticky-box-sticks-to-the-pages-own-scrollport.md)
named as its open line,
[finding 1455](../findings/1455-the-offsets-had-only-one-side-of-zero.md).
Phases [1355](1355-a-scroll-offset-moves-what-the-box-holds.md) and
[1408](1408-a-sticky-box-sticks-to-the-pages-own-scrollport.md) gave a box and
the page their offsets; this phase gives them the side of zero their writing
direction runs to.

## What was wrong

One clamp, written for the left-to-right case, asked of every box and of the
page:

```cpp
auto clamp = [](double want, float hi) {
    if (!std::isfinite(want) || want <= 0.0) return 0.0;
    return std::min(want, static_cast<double>(hi));
};
```

A `dir="rtl"` port holding 500px in 200px answered `100` where Chromium answers
`0`, and `-100` where Chromium answers `-100`: the leftward half of the range
did not exist, and the rightward half was the only one it had.

## The side the box's inline start is on

`clamp_scroll_offset(want, limit, leftward)` is the one clamp now — element
offsets, the page's, and `scrollIntoView`'s per-port clamp:

```cpp
if (!leftward) return want <= 0.0 ? 0.0 : std::min(want, reach);
return want >= 0.0 ? 0.0 : std::max(want, -reach);
```

`leftward` is the scroller's own computed `direction`, so a `dir="rtl"` box, a
`direction: rtl` declaration, and a box that inherits either all answer `-100` for
`scrollLeft = -100` and `0` for `100`, while a `direction: ltr` box inside an RTL
page still moves rightward.

## The page's side is the body's

The page is the one place the deciding box is not the box that scrolls. Chromium
158, on four documents that differ only in the two `dir` attributes:

| document | `scrollTo(150, 0)` | `scrollTo(-150, 0)` |
| :--- | ---: | ---: |
| `<html dir="ltr"><body dir="ltr">` | `150` | `0` |
| `<html dir="ltr"><body dir="rtl">` | `0` | `-150` |
| `<html dir="rtl"><body dir="ltr">` | `150` | `0` |
| `<html dir="rtl"><body dir="rtl">` | `0` | `-150` |

`viewport_scrolls_leftward` asks the body — its computed direction, when it has a
box — and the root element only when there is no body to ask. `window.scroll`,
`scrollTo` and `scrollBy` and the `documentElement.scrollLeft` accessor both go
through it, so the two agree.

## Measured

Chromium 158.0.8127.0, 27 December 2026, on the page the suite builds — a 200px
`dir="rtl"` port with 500px of content, a `direction: rtl` box with no
attribute, a box inheriting `dir="rtl"`, a `direction: ltr` box in an RTL page,
and a page whose body is `dir="rtl"` under 3000px of content:

`at rest 0` · `reach 300` · `100 → 0` · `-100 → -100` · `-1000 → -300` ·
`scrollTo({left:-70}) → -70` · `scrollBy(-30) → -30` · `scrollTop 60 → 60` ·
`direction:rtl → -60` · `inherited → -100` · `ltr box → 60` ·
page `150 → 0` · page `-150 → -150` · page clamp `-(scrollWidth-clientWidth)` ·
`documentElement.scrollLeft = -200 → -200`.

Sixteen checks; the engine answers the same line for line, both through the
suite and through a page regenerated from its own markup and run in the browser.

## Still open

- Nothing is painted at a negative offset: the terminal renderer draws the
  layout's boxes, and a scroll offset is not applied to what it draws (Phase
  [1363](https://github.com/kb019063-hue/jarvis-worker/pull/1363)'s lane).
- `scrollIntoView`'s horizontal deltas are measured rightward; the clamp keeps
  an RTL port's answer inside its range but does not compute the leftward one.
- A sticky box's horizontal sticky view rectangle still reads `left` first, with
  no leftward equivalent of `left: 20px` in an RTL port.
- The document's `scroll` event, `behavior: "smooth"` as an interpolation, and a
  line of text measuring as its glyphs are Phase
  [1408](1408-a-sticky-box-sticks-to-the-pages-own-scrollport.md)'s open lines,
  unchanged.
