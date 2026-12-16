# Phase 1149: a `mask-image` that is no image is refused

**Task:** [docs/tasks/1125-a-mask-image-that-is-no-image-is-kept.md](../tasks/1125-a-mask-image-that-is-no-image-is-kept.md)
**Finding:** [docs/findings/1149-what-is-no-image-is-no-declaration.md](../findings/1149-what-is-no-image-is-no-declaration.md)
**Suite:** `tests/suites/1149-a-mask-image-that-is-no-image-is-refused.cpp`

The landing session found this on the page that tried #1100, and it is older
than #1100: `main` answered it so before the `mask` shorthand set anything.
`mask-image` is a property the style object knows, and the value written to it
was taken as it came — no grammar asked whether it was `none`, an `<image>` or
a list of them. So `style.maskImage = 'bogus'` wrote `bogus`, read it back, and
`cssText` ended with `mask-image: bogus;`, where Chromium 158 refuses the value
and answers what was there before.

Before #1100 the loss could not be seen either: `mask` answered the text that
was written to it whatever its longhands held. #1100 made `mask` read its two
longhands, and a `bogus` in one of them left no shorthand to read: 5 lines of
the landing session's page `mm` were lost, `mask`, `getPropertyValue('mask')`
and a copy's `mask`, on an element and on a rule. #1134 made
`-webkit-mask-image` the other name of `mask-image`, which made the same hole
visible by the prefixed name: 2 lines of the page `wm` were lost at `84b691d`
(`setProperty('-webkit-mask-image', 'bogus', 'important')` kept the priority
and the text; `-webkit-mask-image: bogus; color: red` put a first item where
the browser has none).

## What the references answer

Chromium 158, measured (29 values × 7 doors, and `mask-repeat`'s 10 values;
jsdom 31 was not asked):

| asked | Chromium 158 |
| :--- | :--- |
| `style.maskImage = 'bogus'` (and `20px`, `red`, `no-repeat`, `'a.png'`, `linear-gradient()`, `none, bogus`, `linear-gradient(red, blue) repeat`) | refused: the value, `cssText` and the computed value are what they were |
| `style.maskImage = 'none'`, `none, none`, `linear-gradient(red, blue)`, `url(a.png)`, `url()`, `linear-gradient(red, blue), none` | kept; `url(a.png)` reads `url("a.png")`, `url()` reads `url("")` |
| `style.maskImage = 'var(--x)'`, `'bogus var(--x)'` | kept as written — CSS Variables 1 §3 defers them to computed-value time |
| `setProperty('mask-image', 'bogus', 'important')` | nothing written; `getPropertyPriority` `""`, `length` 0 |
| `style.cssText = 'mask-image: bogus; color: red'` | `color: red;` — `length` 1, `style[0]` `color` |
| a rule `#r { }`, then `rule.style.maskImage = 'bogus'` | `rule.style.cssText` `""`, `rule.cssText` `#r { }`, computed `none` |
| a sheet's own text `#q { mask-image: bogus; color: red; }` | the rule is `#q { color: red; }`, and the element computes `none` |
| `mask-repeat = 'bogus'` (already refused here) | refused; `mask-repeat` keeps what it held |
| a copy made of a text: `d.style.cssText = c.style.cssText` | `d.style.mask` is the shorthand that was there |

## What changed

One function, `normalize_mask_image`, and one line in `normalize_value`,
`src/js/DomStyleBindings.cpp`:

```cpp
if (property == "mask-image") return normalize_mask_image(value, out);
```

`mask-image` is `<mask-reference>#` (CSS Masking 1 §7.10): one layer per
top-level comma, and each layer `none` or an `<image>` — `url()`,
`linear-gradient()` and its siblings, `image-set()` / `-webkit-image-set()`,
`-webkit-gradient()`. A layer that is none of these refuses the declaration
whole, so `none, bogus` writes nothing; a `url()` with nothing in it is a
reference (`url("")`), a gradient with no arguments is not an image. Each layer
is canonicalized where it is kept, so a list is written with one space after
each comma.

A value with a `var()` anywhere is not checked: it is kept as written, because
a var() is not a value until computed-value time and Chromium keeps
`bogus var(--x)` exactly as written. The check sits in `normalize_value`, where
a declaration is parsed, and not beside one accessor, so the style object's
accessor, `setProperty` (with `!important`), a declaration text, a sheet's own
text, `cssText` and a style attribute are all the same door — and a refused
value leaves neither a value nor a priority behind.

`mask-repeat` needed nothing: its keywords were listed and `bogus` was already
refused. What the row asked of it — the same look — is in the suite.

## Verification

- `make -j2 test` passes **1,032 engine suites** and the cross-origin suite's
  114 checks; `tests/suites/1149-a-mask-image-that-is-no-image-is-refused.cpp`
  is one of them and passes alone too
  (`python3 tools/ci/one_suite.py ./build/test_suite tests/suites/1149-….cpp`),
  and in the sanitizer build alone (`make -j2 asan-suite SUITE=tests/suites/1149-….cpp`).
- The page written for this phase, `big` (257 lines, 40 cases: 29 values × 7
  doors, `mask-repeat`'s 10, three sheets' own texts, `CSS.supports`), against
  Chromium 158, `main` at `e259f78` and this branch:

  ```
  big: 257 lines; differ from the browser: main 135, with it 54; mended 81, LOST 0
  ```

  The doors the 15 December session's 5 + 2 lines asked are among the 81:
  `bogus` after a `mask` no longer leaves the shorthand unreadable, a refused
  `setProperty` keeps no `!important`, a refused declaration text leaves no
  first item, and a copy of such a text reads the `mask` that was written.
- The 54 lines that still differ are the ones `main` has too: a computed
  gradient is serialized `linear-gradient(red, blue)`, where Chromium writes
  `linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))`, and `-webkit-gradient()` is
  kept as written.
- Conformance, as CI runs it: tree construction 1973/1973, DOM 678/678, URL
  1188/1188, XML 1718/1718, JS 1154/1158 (its floor), WPT 9570/9824 (254
  listed), `make diff-trees` 1,500 pages 0 differ. `make diff-xml` needs
  `lxml`, which this sandbox has not, and `make fuzz` needs the sanitizer
  build (`build-asan/litebird`), which it does not build here; nothing in this
  phase touches XML or the fuzzers' paths.

The page `mm` (2,861 lines) and the page `wm` (260 lines) of 15 December are
not in this sandbox — `/tmp`, where they were written, does not survive a
session — so the counts above are this phase's own page, written over the same
doors. The suites that came out of those pages (`1005-mask-repeat`,
`1100-mask-shorthand`, `1134-webkit-mask-is-the-other-name-of-mask`) are among
the 1,032 and still pass.

## Still open

`url(var(--x))`, `url(a(b))` and `url(a b)` are kept here and refused by
Chromium 158, because they are bad-url tokens and this engine does not lex url
tokens; that is a tokenizer's question, wider than `mask-image`, and has no row
yet. `CSS.supports` is row
[922](../tasks/922-the-supports-property-list-is-kept-by-hand.md)'s list, and
the six longhands of `mask` this engine has no property for are row
[1100](../tasks/1100-the-rest-of-masks-longhands.md)'s. The copy made from a
style attribute for a `mask` of more layers than its `mask-image` has is row
[1125](../tasks/1125-a-copy-made-from-the-attribute-forgets-that-mask-was-written.md)'s.
