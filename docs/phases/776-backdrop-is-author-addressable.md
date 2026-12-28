# Phase 776 — `::backdrop` is author-addressable

Task: `<dialog>` gets its UA box and centring since Phase 223 — the piece this
phase takes: `::backdrop` is author-addressable (row 75).
Finding 776; agent Whimbrel.

## 1. What was wrong, in one probe

```html
<style>dialog::backdrop { background: rgba(255, 0, 0, 0.5) }</style>
<dialog id="d">x</dialog>
<script>
  d.showModal();
  getComputedStyle(d, '::backdrop').backgroundColor   // "rgba(0, 0, 0, 0.1)"
</script>
```

The author's rule was not in the answer, and the page behind the dialog was
the UA's grey whatever the sheet said. `::backdrop` was parsed as a known
pseudo-element that matched nothing (`Pseudo::Never` in
`src/dom/Selector.cpp`), and the painter drew the colour from a constant —
`DrawBackdropCommand{Color(0, 0, 0, 26)}` in `DisplayList::build`, under the
comment "Author styles reach the dialog but not the backdrop, which is why its
colour is here and not in a stylesheet". `getComputedStyle` took one argument.

The standards say otherwise. CSS Positioned Layout 4 §7.2: "Each element
rendered in the top layer has a `::backdrop` pseudo-element, for which it is
the originating element" — a "fully styleable pseudo-element", with the UA
rule `::backdrop { position: fixed; inset: 0 }`. The Fullscreen Standard's
definition, which that section carries: it "does not inherit from any element
and is not inherited from. No restrictions are made on what properties apply to
this pseudo-element either." HTML §15.3.3 has `dialog::backdrop { background:
rgba(0, 0, 0, 0.1) }`. Selectors 4 §3.2: a pseudo-element is the subject of
its selector and nothing follows it; §17: it counts as a type selector.

## 2. The change

### The selector, in both matchers

`src/dom/Selector.cpp` (what `querySelector`, `matches` and `insertRule` parse)
and `src/css/CssParser.cpp` (the cascade's own parser, kept in step by hand):

- `::backdrop` is recorded as the **pseudo-element of the subject compound**
  (`Compound::pseudo_element`, `Selector::pseudo_element == 3`) rather than as
  a pseudo-class that matches nothing. A compound that names it matches no
  element, so `querySelectorAll('::backdrop')` is empty and `matches` is false.
- Nothing may follow it, and it may not be an argument: `::backdrop span`,
  `::backdrop:hover`, `::backdrop.x`, `::backdrop::before`,
  `dialog::before::backdrop`, `:not(::backdrop)`, `:backdrop` and
  `::backdrop(red)` are not selectors. The script matcher answers `false` from
  `parse`, which is a `SyntaxError`; the cascade's parser marks the selector
  `invalid` and the rule is kept without it, so one bad selector of a list
  does not take the others with it. The rest of the text up to the next `,` or
  `{` is still consumed, so `::backdrop span { … }` drops one selector. For an
  argument of `:is()`, `:not()`, `:where()`, `:matches()` and `:has()` the
  cascade's parser asks the script matcher a second time, with the
  pseudo-class around the argument: the argument alone is a selector list,
  the two together are not when the argument names a pseudo-element, and that
  is what makes the selector invalid.
- Specificity counts it as a type: `::backdrop` (0,0,1), `dialog::backdrop`
  (0,0,2), `.x::backdrop` (0,1,1), `#d::backdrop` and `#w ::backdrop` (1,0,1).
- `SelectorList::matching_specificity_for_pseudo(element, "backdrop")` asks
  the cascade's question — which selector of the list names this
  pseudo-element and has `element` for its originating element — by matching
  every compound but the subject's pseudo-element. `SelectorList::most_specific()`
  is the specificity of a list's most specific selector, matched or not.

### The cascade

`src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`:

- The UA sheet gains the two rules the standards name:

  ```css
  ::backdrop { position: fixed; top: 0; right: 0; bottom: 0; left: 0; display: block }
  dialog::backdrop { background-color: rgba(0, 0, 0, 0.1) }
  ```

  `display: block` is written out because the sheet answers in typed values
  and no layout pass blockifies the backdrop.
- `resolve_backdrop(element)` starts from a default `ComputedStyle` — every
  property at its initial value, no parent to inherit from — and cascades over
  it. The UA sheet's `::backdrop` rules take part only while `element` is the
  document's modal dialog, the one element this engine puts in the top layer;
  for any other element there is no backdrop, and `getComputedStyle` answers
  the same way.
- `cascade_pseudo_element(element, which, style, with_user_agent_sheet)` is
  the cascade `::before` and `::after` already had, now shared: tiers 0 (UA
  normal), 1 (layered author), 2 (unlayered author), 4 (unlayered author
  `!important`), 5 (layered author `!important`), 6 (UA `!important`) — CSS
  Cascade 5 §6.1 with no user sheet — and within a tier by layer, specificity,
  order. For `::backdrop` the specificity of `:is()` is that of the argument
  that matches and of `:not()` and `:has()` that of their most specific
  argument (Selectors 4 §17), as it is for an element's own rules.

### The painter

`DisplayList::build(root_box, top_layer, backdrop_style = nullptr)`: the
backdrop's colour is its computed `background-color`, with `opacity` folded
into the alpha; a null style keeps `Color(0, 0, 0, 26)` for a caller with no
resolver to ask. `src/main.cpp` and `BrowserShell::rebuild_layout()` resolve
the style of `doc->modal_dialog()` and pass it.

### `getComputedStyle(el, "::backdrop")`

`src/js/DomWindowBindings.cpp` takes the second argument, which it ignored:
a string `::backdrop`, ASCII case-insensitive; missing, `null`, `undefined`,
`""`, a number and `backdrop` ask for the element's own style, which is what
Chromium 158 answers for each of them. `src/js/DomStyleBindings.cpp` computes
that block with no element defaults, no presentational hints, no inline style
and no parent (`Block::orphan`): the UA declarations when the element is the
modal dialog, the author's rules by `matching_specificity_for_pseudo`. The
declaration is read-only (`NoModificationAllowedError`).

## 3. Verification

- **`tests/suites/776-backdrop-is-author-addressable.cpp`**, one test in four
  parts. (1) The selector in both matchers: 16 rules written, 8 kept, and of a
  second sheet `:not(::backdrop)`, `:is(::backdrop)`, `:where(::backdrop)` and
  `:has(::backdrop)` dropped while `::backdrop span, dialog::backdrop` keeps
  its second selector; the specificities above; the forms that are not
  selectors; what
  `matching_specificity_for_pseudo` answers for `::backdrop`,
  `dialog::backdrop`, `#w ::backdrop`, `div ::backdrop`; `::before span`
  still parses, as it did. (2) The layout resolver: the UA sheet alone gives
  `rgba(0, 0, 0, 0.1)`, `position: fixed`, `display: block` and initial values
  for everything inherited (`color` black, `font-size` 16px, `font-weight`
  400), and nothing for a dialog that is not modal; an author rule beats the
  UA sheet whatever its specificity; specificity, order, `!important`,
  `:is()`, `:not()`, `:where()`, `inherit`, and the originating element's own
  style untouched. (3) Pixels, through `BitmapRenderer`: the UA backdrop is
  (229,229,229) on a white page and the dialog is still its own green; a red
  author backdrop is (255,0,0); half-transparent is ~128; `opacity: 0.5` on
  an opaque red is (255,~128,~128); `background-color: transparent` leaves
  the page white. (4) The script API through `BrowserShell`:
  `getComputedStyle(el, '::backdrop')` for modal and non-modal elements, the
  second argument's other values, `cssRules.length`, `querySelectorAll`,
  `matches`, the read-only declaration.

  `make suite SUITE=tests/suites/776-backdrop-is-author-addressable.cpp` →
  `one_suite: 1 suite(s) passed, each alone: backdrop_is_author_addressable`.

- **Chromium 158** (the reference harness's browser, `build/reference`), as
  the oracle for the computed styles and the selector grammar. The engine
  answers as Chromium does for: the validity of every form it was asked
  (`SyntaxError` for `::backdrop span`, `::backdrop:hover`,
  `::backdrop::before`, `:backdrop` and `::backdrop.x`; 0 elements and
  `matches` false for `::backdrop`, `dialog::backdrop`, `::BACKDROP`,
  `*::backdrop`, `#d::backdrop`, `:is(dialog)::backdrop`,
  `:not(dialog)::backdrop`, `div ::backdrop`, `dialog > ::backdrop`); author
  rules matching the originating element, `div ::backdrop` and
  `dialog > ::backdrop` matching only a descendant's backdrop; the cascade
  `::backdrop` < `*::backdrop` < `dialog::backdrop` < `#id::backdrop`, an
  `!important` id over an `!important` type, `dialog:modal::backdrop` over
  `dialog:not(:modal)::backdrop`; the UA default of a modal dialog's backdrop
  (`position: fixed`, insets `0px`, `rgba(0, 0, 0, 0.1)`, `opacity: 1`,
  `display: block`); the second argument's values; the read-only declaration.

  It differs in two places, both deliberate or recorded:

  | | Chromium 158 | engine |
  |---|---|---|
  | inheritance | from the originating element (`font-size: 11px`, `color: rgb(3,3,3)` in the probe) | from nothing: initial values (the Fullscreen definition; [csswg#7845](https://github.com/w3c/csswg-drafts/issues/7845) is open) |
  | a non-modal element's backdrop | `position: absolute`, `display: block`, `rgba(0, 0, 0, 0)` | initial values: `position: static`, `display: inline`, `rgba(0, 0, 0, 0)` — no UA rule applies |

- **The checks**, at the merge of `main` `db77a374`: `make test` — all 789
  engine suites, cross-origin 114 checks; `make conformance` 1973/1973;
  `make js-conformance` 1154/1158; `make dom-conformance` 678/678;
  `make url-conformance` 1188/1188; `make wpt` 9570/9824 (254 as listed);
  `make diff-trees` 0 differ; `make reftests` 502 pairs, 329 agree and 173
  disagree, 0 ungraded; `make security-websocket` 66 checks;
  `make -j2 asan-suite SUITE=tests/suites/776-backdrop-is-author-addressable.cpp`
  under ASan/UBSan.

## 4. What is still open

- The backdrop paints **a colour over the viewport** and nothing else. It has
  no box in layout: `background-image`, borders, `backdrop-filter` and shadows
  on `::backdrop` compute and read back (`linear-gradient(red, blue)`,
  `3px`, `0 0 4px red` in the probe) but are not painted, nothing animates,
  and `getComputedStyle` reports `width: auto` where Chromium reports the used
  800×600 of a fixed box with `inset: 0`.
- The top layer is the document's modal dialog alone: a fullscreen element or
  a popover has no `::backdrop` here, and two modal dialogs cannot both be in
  it.
- `getComputedStyle(el, "::before")`, `"::after"` and an unknown
  pseudo-element name still return the element's own style; Chromium returns
  the generated box's style and an empty style respectively.
- `::before span` and `::before:hover` still parse in the script matcher,
  where Chromium 158 throws; and `:is()` in a `::before` or `::after` rule
  still counts as one class
  ([task](../tasks/776-is-and-not-in-generated-content-rules-count-as-one-class.md)).
- The row's other half, the native `<select>` that paints nothing, is not
  taken here.
