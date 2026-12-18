# Phase 1134: `-webkit-mask` is the other name of `mask`

**Task:** [docs/tasks/1125-webkit-mask-is-not-known-as-masks-other-name.md](../tasks/1125-webkit-mask-is-not-known-as-masks-other-name.md)
**Finding:** [docs/findings/1134-an-alias-is-the-property-it-names.md](../findings/1134-an-alias-is-the-property-it-names.md)
**Suite:** `tests/suites/1134-webkit-mask-is-the-other-name-of-mask.cpp`

The landing session found this on the page that tried #1100, and it is older
than #1100: `main` answered it so before the `mask` shorthand set anything.
`-webkit-mask`, `-webkit-mask-image` and `-webkit-mask-repeat` are not names
this engine knew, so a write by the prefixed name wrote nothing, a read by it
answered `""`, and — the line that was lost — `removeProperty('-webkit-mask')`
after a `mask` removed nothing at all, leaving the `mask` and its longhands
where Chromium 158 has neither.

Before #1100 the loss could not be seen: `mask` set no longhand, so after
`mask = …` and a removal by the other name the two longhands read empty, which
is the browser's answer, by accident. #1100 made `mask` set its longhands, and
they stayed. Eight lines of the landing session's page `mm` were lost that way,
on an element and on a rule, for two values.

## What the references answer

Chromium 158, measured (36 questions; jsdom 31 has no `mask` at all and was not
asked):

| asked | Chromium 158 |
| :--- | :--- |
| `style.webkitMask = 'linear-gradient(red, blue) round'` | `cssText` `mask: linear-gradient(red, blue) round;`; `style.mask` and `style.webkitMask` both read it; `style.maskImage` and `style.maskRepeat` set |
| `style.WebkitMask = …` (capital W) | the same: one property, both spellings |
| `style.webkitMaskImage = …`, `style.webkitMaskRepeat = …` | `cssText` `mask-image: …;`, `mask-repeat: …;`; `style.mask` `""`, since no `mask` was written |
| `getPropertyValue` by either name | the same answer as the plain name |
| `style.mask = …; style.removeProperty('-webkit-mask')` | `cssText` `""`, the longhands and both names empty |
| `style.mask = …; style.removeProperty('-webkit-mask-image')` | that longhand gone, the rest of the shorthand still written, `mask` `""` |
| `style.cssText = '-webkit-mask: none; color: red'` | `mask: none; color: red;` — the plain name written |
| `setProperty('-webkit-mask', 'space', 'important')` | `mask: space !important;`, priority `important` by either name |
| `style.webkitMask = 'cover'` | refused; nothing written (the grammar of the shorthand is `mask`'s) |
| a rule `#r { -webkit-mask: … }` | the rule's text `#r { mask: …; }`, its `style.mask` and `style.webkitMask` read it, computed `mask` is the computed `mask` |
| a style attribute `style="-webkit-mask: none"` | kept as written in the attribute, `style.cssText` `mask: none;` |
| `-webkit-mask-mode`, `-webkit-mask-position` in the style object | there (`in style` true) — names of properties this engine has not |

## What changed

Three entries in `webkit_aliases()`, `src/js/DomStyleBindings.cpp`:

```cpp
{"-webkit-mask", "mask"},
{"-webkit-mask-image", "mask-image"},
{"-webkit-mask-repeat", "mask-repeat"},
```

That is enough because the engine reaches a property by one name and every
door reads the same table (`canonicalize_property_name`, Phase 962's work):

- the style object's exotic `get`/`set`/`has` go through `css_name_for`, so
  `style.webkitMask`, `WebkitMask`, `webkitMaskImage` and `webkitMaskRepeat`
  are the plain properties' accessors and no others — a name that stands for
  no property stays an expando, as it should;
- `getPropertyValue`, `getPropertyPriority`, `setProperty` and `removeProperty`
  go through `property_argument`;
- a declaration text — the style attribute, a sheet's rule, `cssText` — is
  canonicalized where it is parsed, so what is kept, listed and written is the
  plain name;
- `computed_value` and the style rule's own text read the same block.

The removal is the shorthand's own: `removeProperty('-webkit-mask')` becomes
`removeProperty('mask')`, which takes the longhands with it and drops the mark
that says a `mask` was written (Phase 1100), and `removeProperty('-webkit-mask-image')`
becomes `removeProperty('mask-image')`, which leaves the shorthand one longhand
short and so reading `""` — both the browser's answers.

## Verification

- `make -j2 suite SUITE=tests/suites/1134-webkit-mask-is-the-other-name-of-mask.cpp`
  passes: the accessor in both spellings, the two longhands by their prefixed
  names, `getPropertyValue` by either name, `setProperty` with `!important`,
  both `removeProperty` calls, a refused value, an empty string, a `cssText`
  written with the prefixed names, a style attribute and a rule, and the
  computed values read by either name.
- The landing session's page `mm` (2,861 lines, 221 cases) against Chromium
  158, main at `284f44a` and this branch:

  ```
  mm: 2861 lines; differ from the browser: main 546, with it 460; mended 86, LOST 0
  ```

  The eight `-webkit-mask` lines the session named are among the 86, each now
  `(empty)` where main keeps the `mask`.
- The page `mk` (2,009 lines, 96 cases): main 1,118, with it 1,030; mended 88,
  LOST 0. Junco's 11,617-line page and the six `1005-mask-*` pages are
  unchanged, LOST 0 (the 11,617-line page was measured on `main`, which has
  #1100: 1,087 either way).
- `make test` passes 1,022 engine suites and the cross-origin suite's 114
  checks. Tree construction 1973/1973, DOM 678/678, URL 1188/1188, XML
  1718/1718, JS 1154/1158 (its floor), WPT 9570/9824 (254 listed), and
  `make diff-trees` 1,500 random pages, 0 differ. `make diff-xml` needs
  `lxml`, which this sandbox has not; nothing in this phase touches XML.

## Still open

`CSS.supports('-webkit-mask', …)` is not this alias's to answer: the supports
list is kept by hand and is row
[922](../tasks/922-the-supports-property-list-is-kept-by-hand.md)'s. The six
longhands of `mask` this engine has no property for are row
[91](../tasks/1100-the-rest-of-masks-longhands.md)'s, and `-webkit-mask-position`,
`-webkit-mask-mode` and their like are their prefixed names when they arrive.
