# `mask-repeat` is not known: its computed value is `undefined`, and the style keeps whatever is written

Found by the landing session on 9 December 2026 on the page that tried
#952 afterwards (`background-repeat: space` and `round`; Grebe), and older
than it: `main` just before #952 (`4f03a00`) and with it answer alike. In
Chromium 158. `el.style.maskRepeat = v`, then `el.style.maskRepeat` and
`getComputedStyle(el).maskRepeat`, for 49 values: all 49 lines differ.

| `v` | Chromium 158: the style, the computed value | here |
| :--- | :--- | :--- |
| `space` | `space`, `space` | `space`, `undefined` |
| `none` (not a value) | `""`, `repeat` | `none`, `undefined` |
| nothing set | `""`, `repeat` | `""`, `undefined` |

So the name is no property of a style here: an assignment makes a field of
the object and nothing reads it. `background-repeat`, with the same
grammar, is known since Phase 952.

**Still open:** `mask-repeat` as a property with `background-repeat`'s
grammar, in the style and in the computed style. Whether the other `mask`
longhands are known was not asked.

Phase 1005 recognizes the longhand, validates and serializes repeat styles,
and computes lists against mask images, including explicit inheritance.
[Phase 1005](../phases/1005-mask-repeat-cssom.md) gives the measurements.
The unrelated existing `mask` shorthand does not expand to its longhands;
that follow-up is [a separate task](1005-mask-shorthand-does-not-set-its-longhands.md).
