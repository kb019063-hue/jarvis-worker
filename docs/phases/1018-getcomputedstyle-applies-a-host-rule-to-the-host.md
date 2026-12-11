# Phase 1018: getComputedStyle applies a `:host` rule to the host

The landing session measured the task row on 8 December 2026 against Chromium 158
([task 923](../tasks/923-getcomputedstyle-does-not-apply-a-host-rule-to-the-host.md)):
twelve hosts, each with a shadow root and a `<style>` of `:host` rules, and ten of
them read `rgb(0, 0, 0)` — the body's colour — where Chromium read the colour of the
`:host` rule that wins. The paint was right where the read-back was black, because
the two paths do not share a cascade: layout matches host rules through its own
selector machinery (`src/css/StyleResolver.cpp`, Phase 909), and the cascade
`getComputedStyle` reads (`compute_block` in `src/js/DomStyleBindings.cpp`) never
saw a host rule at all, for two reasons this phase takes apart.

## Why a `:host` rule could not match

`compute_block` collects sheets with `style_elements_of`, which walks the tree the
element is in — `tree_root_of(element)`. For every element inside a shadow tree the
root is the `ShadowRoot`, and the tree's sheets are collected. For the **host** the
root is the document, so the host's own tree contributed nothing. And had the sheet
been collected, the rule still could not have matched: `SheetRule::selector` is the
script-side `SelectorList` (`src/dom/Selector.cpp`), whose parser took `:host` and
`:host(...)` to `Pseudo::Never` — "a state nothing here is ever in" — and threw the
argument away. A rule that names the host was dropped before any cascade could see
it, in the computed path, at parse time.

## The change

- **`:host` keeps its name and its argument** (`include/litebird/dom/Selector.hpp`,
  `src/dom/Selector.cpp`): a `Pseudo::Host` kind parses the bare pseudo-class
  (`{"host", Pseudo::Host}` in the simple table) and the functional one
  (`:host( <compound-selector> )` compiles its argument as a selector list, where
  `skip_balanced()` used to discard it — and only a compound is a selector there:
  a list, a `:has()`, an empty argument and a combinator list drop the rule, as
  the browser drops them). A script query still matches nothing:
  `SelectorMatcher` carries a `host_context` flag, false everywhere but the host
  matcher below, and `case Pseudo::Host: return host_context;` — so
  `document.querySelector(':host')` answers `null` as it always did, and
  `:host(1)` is now the `SyntaxError` the references throw (the argument is a
  selector list and must parse as one). The static specificity packs §3.1's count
  unchanged: the pseudo-class is one class and the argument sits in
  `PseudoPart::list`, so `:host` is (0,1,0), `:host(.a)` (0,2,0),
  `:host(#h.a)` (1,2,0).
- **a host matcher** (`SelectorList::matching_specificity_for_host`): the
  specificity of the most specific selector of the list that names `:host` as its
  subject — no combinators, one compound, no pseudo-element — and whose every other
  part matches the element, with the `:host()` argument asked of the element through
  the ordinary matcher; -1 when there is none. The static count of the compound is
  the answer, which is why the argument's specificity falls out of it. The landing
  watch's first take of the branch (10 December, 1,760 hosts) sent it back once:
  **in its own shadow tree the host has no features** — `:host`, `:host(...)` and
  `:host-context(...)` match it and nothing else does — so the matcher refuses any
  compound that puts anything beside a `:host` (`:host:not(.x)`,
  `:host(.c):not(.z)`, a class, an id, a type, an attribute, another pseudo-class),
  where the condition belongs in the argument, which is what `:host(.c)` is;
  `:host:host` and `:host(.k):host(.k)` match when their arguments do. With the
  refusal the page answers **mended 1,027, LOST 0** (it had been LOST 70, all of
  the two `:not` shapes); what the page still finds open around the mend is
  [another row](../tasks/1018-the-rest-of-the-host-cascade.md). The page grown to
  2,860 hosts took the branch back once more: **`*:host` matched, and the browser
  refuses it** — `*` is a part of the compound like any other, and the host has no
  feature for it to match. The compound rule is now: a `:host`-family part may
  stand beside another of the family (`:host:host`, `:host(.k):host(.k)`) and
  beside nothing else — no type, no universal (`*|*` included), no class, id or
  attribute, and no other pseudo-class, however well its argument would do on the
  host's features (`:host:is(.k)` matches nothing) — and without a top-level
  `:host` the compound can still name the host **through the argument** of an
  `:is()` or `:where()`: `:is(:host, .inner)`, `:is(:host, .nomatch)` and
  `:where(:host, .inner)` all match, the argument asked with `:host` matchable so
  only its `:host` branches can answer, and `:is(.nomatch)` — no `:host` branch —
  matches nothing, as any plain rule of the tree does. A `:not()` whose argument
  matches under that rule refuses the compound (`:not(:host, .inner)`), as it
  would any element. Grown again, the page answers **mended 2,697, LOST 0** of
  14,797 lines on 3,355 hosts; the 1,974 that stay are the row
  [the rest of the host cascade](../tasks/1018-the-rest-of-the-host-cascade.md)
  names — inheritance into the tree, `:host .inner`'s reach, and the one CSS
  Nesting question the page surfaced (`&:host`: the browser keeps the rule, this
  engine's stylesheet parser drops every `&` rule — a nesting feature, not a host
  one; the host's own computed answers agree). Grown a third time (5,401 hosts,
  23,630 answers), the page took the branch back once more — eight selector
  families, twenty lines each — and the watch asked for **the rule, not the
  list**. The rule the browser answers, branch by branch: a compound can be
  about the host only through `:host`-family parts and through an `:is()`,
  `:where()` or `:not()` whose qualifying branches are judged the same way —
  a branch that is not about the host (`:is(*):host`, `:is(:host):not(.z)`)
  is no question and answers nothing, so the list answers no unless one of
  its branches does (`:is(:host(.nomatch), .inner)`) — and any other simple
  selector in the compound, `*` included, fails it (`:host:is(*)`,
  `:host:not(*)`). `:host()` takes **one compound and nothing else**: a list
  (`:host(.c,.d)`), a `:has()` (`:host(:has(i))`) and an empty argument are
  no selectors and their rules are dropped, a combinator list
  (`:host(.a .b)`) is dropped with them, and `:host(:not(.nomatch))` is kept
  and matches. The page answers **mended 4,444, LOST 20** — the twenty the
  one `@namespace url(…svg); :host(x-a)` selector. The fourth take sent the
  divergence back instead of taking it: in a sheet whose default namespace
  is not the host's, `:host(x-a)` matches nothing, because **a compound of
  a sheet that declares a default namespace is of that namespace** — the
  browser asked (`:host(*)`, `:host(h|x-a)`, `:host(*|x-a)`, `:host(|x-a)`,
  `:host(.c)`, and the general `.c`, `span`, `*` of the same sheet) answers
  one rule with one exempt: every compound is gated by the default
  namespace, classes and ids and attributes included, an explicit
  namespace form (`*|`, `|`, `prefix|`) overrides it for its compound, and
  the one compound exempt is the one whose own part is `:host` — not of
  the sheet's tree, so `:host` and `:host:host` style under any default
  namespace where `:is(:host)` does not. The engine now parses
  `@namespace` at the sheet level (a pre-scan of the text, so the
  declarations hold wherever they appear), qualifies its compounds as they
  are parsed — bare type, bare `*` and typeless compounds take the
  default, `*|` any, `|` none, an undeclared prefix drops the rule — and
  the gate sits in the compound match and in the host judgment with the
  `:host` exemption. The layout resolver has its own parse and is
  untouched, as before. The page answers **mended 4,455, LOST 0** of
  23,630 on 5,401 hosts. The fifth take, a separate namespace page (four
  declarations × 32 selectors, 768 answers), took the branch back once
  more on two doors, and both close on what the browser answers:
  **a `:host` inside a functional argument of a sheet with a default
  namespace is no question about the host** — `:is(:host)` styles nothing
  under an HTML default namespace too, the one place the gate would pass
  it, while a prefix-only declaration refuses nothing — and **the
  `@namespace` rule is a rule of the sheet**: a `CSSNamespaceRule` now
  sits in `cssRules` (type 10, `namespaceURI` and `prefix`, a cssText
  that writes the URI a quoted string), so a sheet of one namespace
  declaration and one dropped style rule counts 1 as the browser's does
  and a valid sheet counts 2. The page answers **mended 207, LOST 0** and
  the wide one **mended 4,602, LOST 0** of 23,630 — the counting mend
  brought the sheet's `rules in the sheet` lines over as well.
- **the shadow tree's sheet joins the host's cascade**
  (`src/js/DomStyleBindings.cpp`): `compute_block`, after the document's and the
  adopted sheets, walks the element's own `shadow_root()` for `<style>` elements and
  stylesheet `<link>`s, parses each through the same `sheet_of` cache, honours
  `sheet.disabled` and the owner's `media` attribute against the window (Phase 864's
  feed), and matches each rule with `matching_specificity_for_host` — so a rule of
  the tree that names no host (`span { ... }`, `div { ... }`) styles the tree's
  contents and not the host, and a `@media` block inside the tree is asked the same
  window question the document's are.
- **the tree context is compared before the specificity** (CSS Scoping 1 §3.3):
  `Matched` carries `from_host_tree`, and the sort compares it at an equal layer —
  for a normal declaration the outer tree wins (the document's rule, the adopted
  sheet, the element's inline style), for an `!important` one the inner tree wins.
  Host rules are pushed at the document's own layers (normal at the document
  sheets', `!important` at the inline one's) precisely so the specificity settles
  rules of one tree against each other and the context settles rules of two trees.

## What the twelve hosts answer now

The task row's four measured lines, with the rules inside the tree:

| the shadow tree's sheet | `getComputedStyle(host).color` here | Chromium |
| :--- | :--- | :--- |
| `:host(div){color:rgb(1,0,0)} :host{color:rgb(2,0,0)}` | `rgb(1, 0, 0)` | `rgb(1, 0, 0)` |
| `:host{color:rgb(2,0,0)} :host(.k){color:rgb(1,0,0)} :host{color:rgb(3,0,0)}` | `rgb(1, 0, 0)` | `rgb(1, 0, 0)` |
| `:host(#h3.k){color:rgb(1,0,0)} :host(div){color:rgb(2,0,0)}` | `rgb(1, 0, 0)` | `rgb(1, 0, 0)` |
| the document's `#h8{color:rgb(9,0,0)}` and the tree's `:host(#h8.k){color:rgb(1,0,0)}` | `rgb(9, 0, 0)` | `rgb(9, 0, 0)` |

and the suite holds what the lines stand for beside them: source order between two
bare `:host` rules of one tree; the tree's `!important` over the document's
`!important` and over the document's normal; the element's inline style over the
tree's normal and under the tree's `!important` (CSS Cascade 5 §6.1 compares the
tree context before what is attached to the element); a plain rule of the tree
styling nothing on the host; a closed root styling the host exactly as an open one;
a tree sheet under a refusing and a matching media query; the argument's specificity
deciding in both orders; a `:host` rule of the document styling nothing, checked
against an `!important` one so a match would have shown; and the script matcher
where it was — `querySelector(':host')` and a shadow-root query both `null`,
`:host(1)` a `SyntaxError`.

## Verification

- **Unit suites:** `All 947 engine test suites passed successfully!` on the merged
  head, `tests/suites/1018-getcomputedstyle-applies-a-host-rule-to-the-host.cpp`
  new among them — the row's table line by line, the meanings above, and the
  four takes of the landing watch pinned (rows h18–h22 the first, h23–h29 the
  second, h30–h42 the third, h43–h53 the fourth, h54–h63 the fifth — the
  functional-argument refusal under both default namespaces and none, the
  prefix-only declaration, and the three rule counts).
- **Corpora:** DOM `678/678` (`100.0%`), JS `1154/1158` (`99.7%`, 0 crashes, 0
  timeouts) — the numbers main had before the phase, moved by nothing.
- **Paint:** unchanged. The layout resolver has its own selector parse and its own
  host matching (Phase 909's), which this phase did not touch; `--dump-paint` on the
  task's page answers as it did.

## Where it runs

`tests/suites/1018-getcomputedstyle-applies-a-host-rule-to-the-host.cpp`; the task
row's own probe (its "How it was seen" block) against a built `build/litebird`.
