# A shadow tree's `:host` rules reach the host's computed style

**Phase 1022, finding 1022.** Task 799 (the row "A shadow tree's `:host` rules do
not reach the host element's own style") lists three open defects. This phase
takes the second: `getComputedStyle(host)` did not see the shadow root's rules
at all, so `:host{color:rgb(7,7,7)}` in a shadow tree answered black. The other
two (the layout resolver's `:host()` specificity, and the document sheet's
`:host` rule) are left open, and the row stays open.

| the case (shadow root's stylesheet, host `<div id=h class="a b">`) | before (main) | after | jsdom 31 and Chromium 158 |
| :--- | :--- | :--- | :--- |
| `:host{color:rgb(7,7,7)}` | black | `rgb(7, 7, 7)` | `rgb(7, 7, 7)` |
| `:host(.a){color:rgb(8,8,8)}` | black | `rgb(8, 8, 8)` | `rgb(8, 8, 8)` |
| `:host{rgb(1)} :host(.a){rgb(2)}`, and reversed | black | `rgb(2, 2, 2)` both | `rgb(2, 2, 2)` both |
| `:host(.zzz){…}` (does not match) | black | black | black |
| `#h{color:rgb(9,0,0)}` (document) with `:host{rgb(1,0,0)}` | black | `rgb(9, 0, 0)` | `rgb(9, 0, 0)` |
| `#h.a{rgb(4)}` with `:host(.a.b){rgb(1)}` | black | `rgb(4, 0, 0)` | `rgb(4, 0, 0)` |
| `:host{rgb(1,0,0)!important}` with `#h{rgb(9,0,0)}` | black | `rgb(1, 0, 0)` | `rgb(1, 0, 0)` |
| `:host{rgb(1,0,0)!important}` with `#h{rgb(9,0,0)!important}` | black | `rgb(1, 0, 0)` | `rgb(1, 0, 0)` |

The rules that are not a shadow's `:host` (a document sheet's `:host`, which
matches no host, and a `:host(.zzz)` that does not match) answer black in all
three, as before.

## The change

`compute_block` (`src/js/DomStyleBindings.cpp`) takes the host's own shadow tree
rules, which are the `ShadowRoot`'s parsed sheets, and keeps those whose selector
is a single `:host` or `:host(arg)` compound that the host matches. The DOM
matcher answers "never" for `:host` (`src/dom/Selector.cpp`), so the host's
answer is made by `shadow_host_specificity`, which uses the argument's matcher
and the selector's specificity (CSS Shadow 1 §3.1; the argument counts as
Phase 909 has it).

Those declarations enter the cascade in layer 1 (normal) or layer 6
(`!important`), above the document's normal ones (layers 1 and 2) and below its
`!important` ones (4 and 5), and each one is marked as coming from the shadow
tree. Within a layer the sort puts the tree-context rules before the others,
so a normal shadow `:host` rule loses to every document declaration whatever its
specificity (CSS Scoping 1 §3.3). The `!important` shadow rule is in layer 6, so
it beats the document's `!important` as well. The declarations are kept in a
`std::deque`, so the pointers the sort holds stay valid.

## What it measures

- `tests/suites/1022-a-shadow-trees-host-rules-reach-the-host-style.cpp`, one
  `TEST`, with the answers above. It fails at its first assertion on main, and
  passes with the change.
- The differential probe (`/tmp/p1022/probe.py`, `/tmp/p1022/imp.py`) against
  jsdom and Chromium: every case in the table agrees.

## What is still open

- **The shadow child's inherited colour.** A `span` in the shadow tree answers
  black for `getComputedStyle` where the references answer the host's colour,
  even with no `:host` rule (a host's inline `color` is not inherited into its
  shadow tree). `parent_element_of` stops at the `ShadowRoot`, which is not an
  element, so inheritance does not cross into the host. This is a separate
  defect (inheritance, not the cascade), and it is not fixed here.
- The layout resolver's `:host()` specificity, and a document sheet's `:host`
  rule: the rest of task 799.
