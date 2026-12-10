# A shadow tree's `:host` rules do not reach the host element's own style

**Still open:** the rules of a shadow tree that name `:host` or `:host()` style the host element in two ways that
are both wrong, measured on 5 December 2026 while Phase 799 was counting `:host()` in a pseudo-element's cascade.

- **The layout resolver counts `:host()` as one class.** With `:host{color:rgb(1,1,1)}` and
  `:host(.a){color:rgb(2,2,2)}` in the shadow root's own stylesheet, on `<p id=x class="a b">`, the engine paints
  `rgb(2, 2, 2)` when `:host(.a)` is written last and `rgb(1, 1, 1)` when `:host` is; Chromium 158.0.8127.0 and
  jsdom 31.0.0 paint `rgb(2, 2, 2)` in both orders. CSS Shadow 1 §3.1: "The specificity of `:host()` is that of a
  pseudo-class, plus the specificity of its argument", which is what the script's matcher
  (`SelectorSpecificity::of_complex`) and Phase 799's `specificity_of` count.
- ~~**`getComputedStyle(host)` does not see the shadow tree's rules at all.**~~ **Done in Phase 1022**
  ([phase](docs/phases/1022-a-shadow-trees-host-rules-reach-the-host-style.md), [finding](docs/findings/1022-the-host-takes-its-shadow-rules.md)):
  the host's computed style takes the shadow root's `:host` rules, as both references answer. Its shadow children's
  inherited colour is still wrong, a separate inheritance defect (see the phase).
- **A `:host` rule in the document's own stylesheet is dropped.** The parser leaves such a selector with no parts,
  so `index_sheet` does not index it and `match_selector_impl` refuses it; and `:host` matches any element that
  has a shadow root, wherever the rule is. Both references match `:host` only in a shadow tree's stylesheet.

## Files

`src/css/StyleResolver.cpp` (`resolve_style`'s host block and `indexed_candidates`, `match_selector_impl`'s
`add_part_spec`, `matches_simple_selector`'s `host` case), `src/css/CssParser.cpp` (`:host()` does not set
`has_dynamic_specificity`), `src/js/DomStyleBindings.cpp` (`compute_block`), `tests/suites/`

## Described in

CSS Shadow 1 §3.1 (`:host`, `:host()`, and their specificity; `css-shadow-1/Overview.bs` of `w3c/csswg-drafts`);
jsdom 31.0.0 and Chromium 158.0.8127.0, measured on 5 December 2026 with the two installs `make diff-selectors`
uses (`build/jsdom`, `build/reference`)

## Note

**Phase 799 made a pseudo-element's cascade count `:host()` the standard's way, and the host's own style is the
next place the same count is read.** The generated box of a host is styled by the same lambda as every other
pseudo-element, so `:host(.a)::before` is (0,2,1) there and the host element itself is still (0,1,1) for
`:host(.a)`. The two answers are one function apart: `cascade_pseudo_element`'s `specificity_of` and
`resolve_style`'s `match_selector_impl`.
