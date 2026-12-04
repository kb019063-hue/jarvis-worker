# Finding 776 — the backdrop's colour lived in the painter

Status: **resolved for the modal dialog's backdrop**: `::backdrop` is a
pseudo-element with a cascade of its own in both selector matchers, the UA
sheet's rules and the author's rules are cascaded over initial values, the
painter draws the computed `background-color` with `opacity` folded in, and
`getComputedStyle(el, "::backdrop")` reports it. What is still open: the
backdrop is a flat colour over the viewport (no image, border, shadow, filter
or animation), only the document's modal dialog has one, and
`getComputedStyle` for `::before`, `::after` and an unknown pseudo-element
still returns the element's own style. Phase 776,
`docs/phases/776-backdrop-is-author-addressable.md`.

## The finding

`::backdrop` was a name the engine knew and gave nothing to. The selector
parser mapped it to `Pseudo::Never`, so `dialog::backdrop { … }` was a rule
that matched nothing, and `DisplayList::build` painted the top layer's
backdrop from a constant:

```cpp
// The top layer: the UA's `::backdrop` over the whole viewport, and
// then the dialog's own subtree in front of it. Author styles reach
// the dialog but not the backdrop, which is why its colour is here
// and not in a stylesheet.
list.add(DrawBackdropCommand{Color(0, 0, 0, 26)});
```

The comment was the finding in one sentence: a value a stylesheet should
carry was a literal in the painter, because no selector could reach it.
`getComputedStyle` took a single argument, so a script could not read the
backdrop either.

## Why nothing noticed

Every modal dialog in the corpus and in the real pages was drawn with the
UA's own `rgba(0, 0, 0, 0.1)`, which is what the constant is; a page that
styled its backdrop was a page whose rule was dropped without a word, as an
unknown pseudo-element's rule is. The suites asserted the grey, and the
holdout frames were compared against a Chromium that had the same UA
default. Nothing in the engine's own tests ever wrote a `::backdrop` rule.

## The rule it breaks

CSS Positioned Layout 4 §7.2 gives every element in the top layer a
`::backdrop` pseudo-element "for which it is the originating element", and
calls it a "fully styleable pseudo-element"; the Fullscreen Standard's
definition, which that section carries, says it "does not inherit from any
element and is not inherited from. No restrictions are made on what
properties apply to this pseudo-element either." A style the author writes
and the cascade drops is not a style.

## The fix

Phase 776, section 2. `::backdrop` is the pseudo-element of the subject
compound in both matchers, and nothing may follow it (§3.2); its specificity
is a type's (§17). `StyleResolver::resolve_backdrop` cascades the UA sheet's
`::backdrop` and `dialog::backdrop` rules — for the document's modal dialog
alone — and the author's rules over initial values, through the cascade
`::before` and `::after` already had. `DisplayList::build` takes that style
and paints its `background-color` with `opacity` folded into the alpha; a
caller with no resolver still gets the UA's colour. `getComputedStyle` takes
the second argument.

## What it still costs

- A colour, not a box. The backdrop is one rectangle over the viewport:
  `background-image`, borders, `backdrop-filter` and shadows compute and read
  back but are not painted, nothing animates, and `width` reads `auto` where
  Chromium reports the used size of a fixed box with `inset: 0`.
- One top-layer element: the document's modal dialog. Fullscreen elements and
  popovers have no backdrop here.
- Inheritance follows the Fullscreen definition (from nothing), where
  Chromium 158 inherits from the originating element;
  [csswg#7845](https://github.com/w3c/csswg-drafts/issues/7845) is open on
  what `::backdrop` is to be.
- A backdrop of an element that is not in the top layer gets no UA rule, so
  its `position` is `static` and its `display` `inline` where Chromium says
  `absolute` and `block`.
- `getComputedStyle(el, "::before")`, `"::after"` and an unknown name return
  the element's own style; `::before span` and `::before:hover` still parse
  in the script matcher, where Chromium 158 throws.
