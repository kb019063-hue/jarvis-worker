# Phase 1136 — a `mask-image` that is no image is refused, in the style object and in a sheet

Task: "A `mask-image` that is no image is kept as it was written"
(`docs/tasks/1125-a-mask-image-that-is-no-image-is-kept.md`; its row is
struck through in this pull request). Finding 1136; agent Avocet.

## 1. What was wrong

`mask-image` is one of the properties the style object knows
(`src/js/DomStyleBindings.cpp`), and nothing asked whether what was
written to it was a value. `el.style.maskImage = 'bogus'` was stored,
`el.style.maskImage` answered `bogus`, `getComputedStyle(el).maskImage`
answered `bogus`, and `el.getAttribute('style')` ended with
`mask-image: bogus;`. The same was true of a style rule's style object
and of a declaration written into a sheet.

The property's grammar is `none | <image>#`: the initial `none`, or a
comma-separated list of images, each layer holding one image function.
Chromium 158 refuses anything else and leaves the property as it was.
Measured on 15 December 2026 against Chromium 158.0.8127.0, on a page
with `body { margin: 0 }`:

| written | Chromium 158 | before this phase |
| :--- | :--- | :--- |
| `style.maskImage = 'bogus'` | refused; the property keeps its previous value (`''` when it had none) | `bogus` |
| the same | `getComputedStyle(el).maskImage` | `bogus`; Chromium answers the initial `none` |
| `style.maskImage = 'none, none'` | `none, none` | `none, none` |
| `style.maskImage = 'url(x.png)'` | `url("x.png")` | `url("x.png")` |
| `style.maskImage = 'linear-gradient(red, blue)'` | `linear-gradient(red, blue)` | `linear-gradient(red, blue)` |
| `#s { mask-image: bogus }` | the declaration is dropped; the computed value stays `none` | `bogus` |
| `#t { mask-image: url(y.png) }` | `url("y.png")` | `url("y.png")` |

## 2. What the value is

`mask-image` takes `none` or a list of images, and the list is a list of
*layers*, not of references: one layer holds one image function, and the
functions are `url()`, `linear-gradient()`, `radial-gradient()`,
`conic-gradient()`, their `repeating-` forms, `image-set()`,
`-webkit-image-set()` and `image()`. A layer may write `none` instead of
an image, which is how a list gets more layers than it has references.

Three details decide the edges of the grammar.

- `url()` with nothing in it is a reference all the same; Chromium 158
  keeps it as `url("")`, and the `mask` shorthand already did
  (`tests/suites/1100-mask-shorthand.cpp` asserts it). A gradient with
  no arguments is none, so `linear-gradient()` is refused.
- One reference per layer. `url(a.png) url(b.png)` is two references in
  one layer, which no image property takes; `url(a.png) none` and
  `url(a.png), url(b.png)` are the same shape of mistake and are refused
  for the same reason.
- `attr(x)` is a reference whose value comes from the element, and the
  browser keeps it as written — as do `background-image`,
  `list-style-image` and `border-image-source`. `is_image_function` does
  not name it, so `mask-image` takes it separately and canonicalizes it
  the way the fallback for an unregistered property does.

A fourth edge is the shape of the token rather than its grammar: a
`url(` that the end of the input closes is a reference. `split_function_token`
requires a closing `)`, so `url(a.png` was refused; the browser and `main`
read `url("a.png")`, and so does the engine for `background-image: url(a.png`.
The function now recognises the unclosed form before refusing it, checks
that the inside holds no unquoted `)`, closes a quoted argument that never
closed, and rebuilds the token so that `canonicalize_css_value` writes it
closed. `url(a.png) url(b.png` is still refused, because the inside then
holds a `)`.

The same rule covers every other image function: `linear-gradient(red,
blue`, `radial-gradient(red, blue` and `image-set(url(a.png) 1x` read back
closed, because the token ends with the value. The inside must hold no
unclosed function of its own — `linear-gradient(red, rgb(0, 0, 255` is
refused. `url(` with nothing in it is the exception: the end of the input
closes it, and it reads back `url("")`, exactly as `url()` does.

A value that cannot be judged before substitution is kept as written:
`var(--m)`, `var(--m, none)`, `env(x)`, `if(media(print): none; else:
url(a.png))` and `light-dark(url(a.png), url(b.png))` wait for a custom
property, an environment or a condition, and Chromium 158 keeps them in
the style object. The check looks for a `var(`, `env(`, `if(` or
`light-dark(` token outside a string and outside the address of a `url()`;
a string such as `url("if(a.png")` holds none, and `url(a.png), var(--m)`
keeps its one reference beside the value that waits.

A comment beside the value is kept as well: `url(a.png) /* c */` and
`/* c */ url(a.png)` are not changed by the write path, and the browser
keeps them. A comment is not a token, so the layer is read for its
function with the comments taken out, and the read-back keeps them.

The `-webkit-` spellings are references too. `is_image_function` named
`-webkit-image-set` but not the old gradients, so `-webkit-linear-gradient(red,
blue)`, `-webkit-gradient(linear, left top, left bottom, from(red), to(blue))`
and `-webkit-cross-fade(url(a.png), url(b.png), 50%)` were refused while
`main` and the browser keep them; they are named now, and the unprefixed
`cross-fade()` is still refused.

## 3. What changed

One new function in `src/js/DomStyleBindings.cpp`, placed just before
`normalize_mask`:

    bool normalize_mask_image(const std::string& value, std::string& out) {
        if (ascii_lower(trim(value)) == "none") { out = "none"; return true; }
        const std::vector<std::string> layers = split_top_level_commas(value);
        if (layers.empty()) return false;
        std::vector<std::string> normalized;
        for (const auto& layer : layers) {
            std::string item = trim(layer);
            if (ascii_lower(item) == "none") { normalized.push_back("none"); continue; }
            // A value that waits for substitution is kept as written.
            if (has_unresolvable_token(item)) {
                normalized.push_back(canonicalize_css_value("mask-image", item));
                continue;
            }
            // A comment is not a token; it is kept in the read-back.
            std::string bare = strip_comments(item);
            std::string name, args;
            bool closed = split_function_token(bare, name, args);
            std::string source = item;
            if (!closed) {
                // A function the end of the input closes: the token ends
                // there and reads back closed.
                const std::size_t open = bare.find('(');
                if (open == std::string::npos || open == 0) return false;
                const std::string head = ascii_lower(bare.substr(0, open));
                if (has_unquoted_char(head, ')')) return false;
                std::string inner = bare.substr(open + 1);
                if (inner.empty()) return false;
                if (head == "url" && has_unquoted_char(inner, ')')) return false;
                if (!balanced_parens(inner)) return false;   // an unclosed inner one
                if (head == "url") { /* close a quoted argument that never closed */ }
                bare = bare + ")";
                name = head;
                args = inner;
                source = bare;
            }
            // One reference per layer; a `url()` inside another function's
            // arguments is that function's, not a second image.
            if (count_references(source) > 1) return false;
            // `attr()` is a reference whose value comes from the element.
            if (ascii_lower(name) == "attr") {
                normalized.push_back(canonicalize_css_value("mask-image", source));
                continue;
            }
            if (!is_image_function(ascii_lower(name))) return false;
            if (ascii_lower(name) != "url" && trim(args).empty()) return false;
            normalized.push_back(canonicalize_css_value("mask-image", source));
        }
        out = join_strings(normalized, ", ");
        return true;
    }

    if (property == "mask-image") return normalize_mask_image(value, out);

`normalize_value` is what a declaration goes through — in the style
object (`style.maskImage = …`, `style.cssText`, `style.setProperty`),
in a style rule's style object, and in a sheet's declaration — so one
dispatch covers all three. A refused value is dropped whole: the property
keeps what it held, which is what Chromium does.

Three helpers sit beside it. `has_unresolvable_token` finds a `var(`,
`env(`, `if(` or `light-dark(` outside a string and outside the address of a
`url()`. `strip_comments` removes `/* … */` from a layer so that a comment
beside the value does not hide its function. `count_references` counts the
`url()` calls a layer carries at its own level, which is the difference
between `url(a.png) url(b.png)` (two images in one layer, refused) and
`image-set(url(a.png) 1x, url(b.png) 2x)` (one image set, kept). And
`is_image_function` gained the six old `-webkit-` spellings; nothing else
about it changed.

The `mask` shorthand needed no edit of its own. Its layer parser already
ends by asking `normalize_value("mask-image", …)` for the list of images
it collected, so `mask: bogus` is still refused and `mask: none`,
`mask: none, none` and `mask: url()` still keep exactly what they kept.
`mask: url(a.png) url(b.png)` is still refused by the layer parser's own
component test, and `mask: url(a.png) none` likewise.

## 4. How it was verified

    make -j2 suite SUITE=tests/suites/1136-a-mask-image-that-is-no-image-is-refused.cpp

prints `PASSED` for `a_mask_image_that_is_no_image_is_refused`. The
suite writes `bogus` to an empty style object and asserts that the
attribute, the read-back and the computed value are all unchanged; that
`none`, `url(x.png)`, `linear-gradient(red, blue)` and `none, none` are
kept and read back as Chromium writes them; that clearing gives `none`
again; that `setProperty('mask-image', 'bogus')` is refused; and that a
sheet's `mask-image: bogus` leaves the computed value at `none` while
`mask-image: url(y.png)` computes to `url("y.png")`.

Before the edit the same page answered `bogus` for all three of the first
assertions (measured with a scratch suite that printed
`mask-image: bogus; | bogus | bogus` after the assignment), so the suite
guards the behaviour rather than the mechanism.

The suite also covers the two edges a landing trial found afterwards
(`#1136` at `ec84fa6`, page `mi`, 11 lines of 646): `attr(x)` is kept as
written — in the attribute, over a good value and in a sheet's rule — and
a `url(` closed by the end of the input reads back `url("a.png")`, both
quoted and unquoted. `url(a.png) url(b.png)` is still refused, and
`linear-gradient()` still is.

The second trial (`#1136` at `51ef278`, page `mj`) named five more kinds,
and each has a case. The `-webkit-` spellings are kept: `-webkit-linear-gradient(red,
blue)`, `-webkit-gradient(linear, left top, left bottom, from(red), to(blue))`
and `-webkit-cross-fade(url(a.png), url(b.png), 50%)`, both through the style
object and through `style.webkitMaskImage`, and in a sheet's rule. A function
closed by the end of the input is kept and read back closed: `linear-gradient(red,
blue` and `image-set(url(a.png) 1x`; `linear-gradient(red, rgb(0, 0, 255` is
refused, because the inner `rgb(` never closes. A value that waits for
substitution is kept: `var(--m) , none`, `url(a.png), var(--m)`, `env(x)`,
`if(media(print): none; else: url(a.png))` and `light-dark(url(a.png),
url(b.png))`, the last also in a sheet's rule. A `url(` with nothing in it
is kept as `url("")`, which the first trial of `mi` had already shown. A comment beside the value is
kept: `url(a.png) /* c */` and `/* c */ url(a.png)`. `image-set(url(a.png) 1x,
url(b.png) 2x)` keeps its two addresses, which are one image set, while
`url(a.png) url(b.png)` is still refused.

The two neighbouring mask suites still pass against the same binary:
`tests/suites/1005-mask-repeat.cpp` (`mask_repeat_cssom_declarations_and_computed_layers`)
and `tests/suites/1100-mask-shorthand.cpp`
(`a_mask_shorthand_sets_its_longhands_and_resets_them`), which is the
control that the new check did not take `mask: none` or `mask: url()` away.

The same suite passes in the sanitizer build:
`make -j1 asan-suite SUITE=tests/suites/1136-a-mask-image-that-is-no-image-is-refused.cpp`
builds `build-asan` with `-fsanitize=address,undefined`, compiles the
suite with `-O0 -g0` and prints `PASSED`.

## 5. What is still open

`mask-repeat` is not checked against its own grammar here; the task's
page did not ask for it, and the row's `**Still open:**` said so. The
arguments of an image function are validated only for their shape: an
unclosed one inside (`linear-gradient(red, rgb(0, 0, 255`) is refused,
while `linear-gradient(bogus)` is kept as a gradient, because nothing in
this row asked what a gradient's stops are. And the `mask` shorthand's
own layer grammar — positions, sizes, boxes, composites — is unchanged;
only its image list now goes through the new check, which it already did
through `normalize_value`.
