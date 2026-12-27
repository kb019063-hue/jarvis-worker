# Finding 1455 — the offsets had only one side of zero

- **Phase:** [1455 — an RTL scroller scrolls leftward from zero](../phases/1455-an-rtl-scroller-scrolls-leftward-from-zero.md)
- **Suite:** `tests/suites/1455-an-rtl-scroller-scrolls-leftward-from-zero.cpp`
- **Roadmap:** Wave 3 row 19, *`overflow: auto` actually scrolls, `position: sticky` robustness*
- **Date:** 2026-12-27

## What a page saw

```html
<div id=a dir="rtl" style="width:200px;height:60px;overflow:auto">
  <div style="width:500px;height:10px">wide</div>
</div>
<script>
  a.scrollLeft = 100;    // Chromium 158: 0.    The engine: 100.
  a.scrollLeft = -100;   // Chromium 158: -100. The engine: 0.
  a.scrollLeft = -1000;  // Chromium 158: -300. The engine: 0.
</script>
```

A right-to-left box has no rightward side to scroll into: its inline start is
its right edge, so the offsets run leftward from zero into the negative. The
engine's clamp was one lambda, written for the left-to-right case and asked of
every box:

```cpp
auto clamp = [](double want, float hi) {
    if (!std::isfinite(want) || want <= 0.0) return 0.0;   // no side at all
    return std::min(want, static_cast<double>(hi));
};
```

## Why it survived

Two reasons, and the second is the interesting one. First, nothing in the
element path ever asked what `direction` the box had — the clamp had no
parameter for it, so a page could not have said anything the clamp would hear.

Second, **the page's own side is not the root element's direction**, which is
what anyone reading the spec would reach for. Chromium 158 answers:

| document | `scrollTo(150, 0)` | `scrollTo(-150, 0)` |
| :--- | ---: | ---: |
| `<html dir="ltr"><body dir="ltr">` | `150` | `0` |
| `<html dir="ltr"><body dir="rtl">` | `0` | `-150` |
| `<html dir="rtl"><body dir="ltr">` | `150` | `0` |
| `<html dir="rtl"><body dir="rtl">` | `0` | `-150` |

The body decides, both ways about. A mend that asked the root element would
have answered the third row wrong and looked right on the first two.

## What it fixed, and what it did not

`scrollLeft`, `scroll()`, `scrollTo()`, `scrollBy()` and `scrollIntoView`'s
clamp now all go through one `clamp_scroll_offset(want, limit, leftward)`, and
`leftward` is the box's own computed `direction` — the page's is its body's,
the root element's when there is no body with a box. Fifteen lines of the suite
agree with Chromium 158, and the LTR suites that existed before answer what they
answered.

It does not paint anything at a negative offset (that is Phase 1363's lane), does
not make `scrollIntoView`'s horizontal deltas run leftward — it clamps into the
range but measures rightward — and does not give a sticky box a leftward sticky
view rectangle. Each is named in the phase's *Still open*.
