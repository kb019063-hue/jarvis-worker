# The invalid value colours the edges that parse

**The invalid value colours the edges that parse.** `border-color` is `<color>{1,4}` (CSS Backgrounds 3 §2.1) and is one declaration: a value that is not one to four colours invalidates it whole (CSS Syntax 3 §4.1.4), so no edge takes a colour from it and an earlier declaration of the same property still stands. Chromium 158 does that on every door — the used style, `getComputedStyle`, the rule's `cssText` and the style attribute all behave as though the declaration were never written. The engine's one-to-four split took the first four tokens and let each longhand parse on its own, so the declaration applied to whichever edges the parser accepted, on three separate doors, and the computed read hid two of them.

Measured on 22 December 2026 against Chromium 158.0.0, the install `make diff-selectors` uses (`build/reference`), at 800x600 with `color: #336699` on the element so `currentcolor` is neither black nor the background.

## The cascade door

`expand_shorthand`'s one-to-four branch (`src/css/StyleResolver.cpp`) splits `val` into components and copies each into its side's longhand with no group validation; `apply_longhand` then keeps the initial value for whichever component its parser rejects.

- `border-color: red 5px` — the top and bottom edges paint red, the left and right `currentcolor`: the minimal page's top border at (400, 10) is `(255, 0, 0)` where Chromium paints `(51, 102, 153)`.
- `border-color: red green blue yellow black` — a fifth value is not four; Chromium paints `currentcolor` on all four edges, the engine paints the four colours (2,420 differing pixels on the quartet probe page with the `blue`-under-`red 5px`, lone-`inherit` and `red inherit` boxes beside it).
- `border-color: blue; border-color: red 5px` — Chromium drops the invalid second declaration and keeps the blue on all four edges; the engine applied `red` over it on the top and bottom (part of the 1,974 pixels of the family probe page, whose `margin`/`border-width`/`border-style` cases are the sibling row's).

The computed read does not find this: `computed_value` expands the shorthand on demand through `declared_value`, and the expansion takes the same first four tokens — the browser and the engine both answer `currentcolor` while their border rings differ. Every door of this defect is measured as pixels (`--render-png` plus the `diff.py` decoder) or via `--dump-paint`.

## The style-object doors

The style object expands a shorthand twice, in `expand()` for the rule and attribute path and in `expand_inline_shorthand` for the style object's own path (`src/js/DomStyleBindings.cpp`). Both accept a component whose `normalize_value` accepts it, and both gate the "a CSS-wide keyword is the whole shorthand, never one side beside another" rule on `name == "margin"` alone.

- `border-color: red inherit` — Chromium's rule stores nothing (`rule #c1 []`), its element reads `currentcolor` on all four edges; the engine stored four longhands with `red` on top and bottom and answered `red` from `getComputedStyle` (the one computed divergence of the probe page; the used style differs too, since the stored colours reach paint).
- `margin` had the check, which is why the family's other members were only found in the cascade: `inset: 1px red` reads `left: 100px; top: 10px` in Chromium and `left: 0px; top: 1px` in the engine — the sibling row's computed divergence.

## What the fix changed

Three sites, one rule each:

1. `expand_shorthand` group-validates `border-color` before the split: 1–4 components, each accepted where `apply_longhand` would accept it on its own (`currentcolor` and `Color::try_parse`, which resolves system colours), a CSS-wide keyword (`inherit`/`initial`/`unset`/`revert`/`revert-layer`) only as the whole value; anything else `return false`, so `apply_declaration` drops the whole declaration as parse-invalid.
2. `expand()`'s `FourSides` case widens the global-keyword-alone gate to `border-color`.
3. `expand_inline_shorthand` widens the same gate.

After the change the quartet probe page is pixel-identical to Chromium (**2,420 → 0**), the family probe's border-color cases are identical, `getComputedStyle`, the rule's `cssText` and the style-attribute read-back agree with Chromium on all eight cases of `tools/computed/1344-multi-value-border-color.py`, the seven-case page of the reftest matches (**0 differing pixels**), and `tools/conformance/render_check.py` matches **90/90**. The valid controls — four values, `currentcolor` among colours, lone `inherit`, lone `initial`, inline read-back of `red green blue yellow` — were identical before the change and stay identical.

## Left open, filed as rows

Two defects the probes found beside this one are not fixed here; each is a row under the task's row in `AGENTS.md` with its own file:

- **An invalid token in a box shorthand leaves the others applied** (`docs/tasks/1344-an-invalid-token-in-a-box-shorthand-leaves-the-others-applied.md`) — the same one-to-four split with no group validation behind `margin`, `padding`, `border-width`, `border-style` and `inset`, and the `border` shorthand taking the last width and colour it sees (measured: 1,974 and 3,136 pixels on the two probe pages, plus `inset: 1px red`'s computed divergence).
- **A lone `inherit` answers getComputedStyle, not the used style** (`docs/tasks/1344-a-lone-inherit-answers-getcomputedstyle-not-the-used-style.md`) — a lone CSS-wide keyword resolves in the style object and never reaches the cascade (measured: 440 pixels on `margin`, 12,334 on `border-width`, 1,000 on `border-color`, each with the computed value agreeing).

Also seen and not pursued here, both behind the same leniency the fix did not touch: `@supports (border-color: red 5px)` answers true where Chromium answers false (`css_keyword_value_is_valid` is lenient for `border-color`, an open row of its own), and `border-color: light-dark(a, b)`'s acceptance in the two expansion doors follows `normalize_value` rather than the cascade's `try_parse` — unmeasured either way.
